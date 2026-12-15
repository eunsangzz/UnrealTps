"""Bake the four archer HUD glyphs into UI textures with Unreal Python."""
import math
import os
import random
import struct
import zlib
import unreal as ue


def chunk(tag, data):
    return struct.pack(">I", len(data)) + tag + data + struct.pack(">I", zlib.crc32(tag + data))


def icon(index, tint):
    rng = random.Random(index)
    stars = [(rng.random()*100, rng.random()*100, rng.uniform(.25,1.5)) for _ in range(46)]
    shafts = [
        [(18,82,37,12,1), (18,82,79,21,1.15), (18,82,88,63,1)],
        [(11,89,90,10,1.7)],
        [(9,91,62,38,1.2)],
        [(43,3,14,54,.8), (77,0,31,85,1.1), (98,20,61,89,.95)],
    ][index]
    frames = []
    for x,y,u,v,w in shafts:
        length = math.hypot(u-x,v-y)
        frames.append((u,v,(u-x)/length,(v-y)/length,length,w))

    def pixel(x,y):
        r = math.hypot(x-50,y-50)
        glow = .1 + .54*math.exp(-r*r/1050)
        white = 0
        for u,v,dx,dy,length,width in frames:
            t = (u-x)*dx+(v-y)*dy
            side = (u-x)*dy-(v-y)*dx
            a = abs(side)/width
            if -3 < t < length+6:
                glow += .62*math.exp(-a*.27)
                if 0 < t < length:
                    if a < 1.65 or (t < 19*width and a < t*.51/width and t < (13+.66*a)*width):
                        white = max(white, 1 if side < .6 or a < 1 else .55)
                    if length-16 < t < length-5 and abs(a-(t-length+17)*.5)<1.4:
                        white = max(white,.78)
                    if abs(a-5)<.52 and 17<t<length*.88:
                        glow += .9
        if index==1:
            d = math.hypot((x-52+y-48)*.55,(x-52-y+48)*1.9)
            glow += 1.7*math.exp(-abs(d-21)*.4)
        if index==2:
            d = math.hypot(x-62,y-38)
            angle = math.atan2(y-38,x-62)
            flame = 12+21*abs(math.sin(angle*5))**7+4*math.sin(11*angle)
            glow += 1.8*math.exp(-abs(d-26)*.4)+max(0,1-d/38)*1.9
            if d<flame:
                white = max(white,1-d/47)
        if index==3:
            glow += max(0,1-abs(y-77)*.08)*.62
        for u,v,size in stars:
            if abs(x-u)+abs(y-v)<size:
                white = max(white,.72)
        return bytes(int(min(255, (8+c*glow)*(1-white)+h*white)) for c,h in zip(tint,(255,243,181)))

    pixels = bytearray()
    for row in range(192):
        pixels.append(0)
        for col in range(192):
            pixels.extend(pixel(col/1.92, row/1.92))
    return bytes.fromhex("89504e470d0a1a0a")+chunk(b"IHDR", struct.pack(">IIBBBBB",192,192,8,2,0,0,0))+chunk(b"IDAT",zlib.compress(pixels))+chunk(b"IEND",b"")


for idx, (name, tint) in enumerate([("MultiShot",(10,163,132)),("PiercingShot",(128,55,195)),
                                     ("ExplosiveArrow",(234,51,9)),("ArrowRain",(185,109,22))]):
    source = os.path.join(ue.Paths.convert_relative_path_to_full(ue.Paths.project_saved_dir()), "T_"+name+".png")
    with open(source, "wb") as out:
        out.write(icon(idx,tint))
    task = ue.AssetImportTask()
    for key,value in dict(filename=source,destination_path="/Game/RPG/UI/Archer",automated=True,replace_existing=True,save=False).items():
        task.set_editor_property(key,value)
    ue.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    texture = ue.load_asset("/Game/RPG/UI/Archer/T_"+name)
    texture.set_editor_property("compression_settings",ue.TextureCompressionSettings.TC_EDITOR_ICON)
    texture.set_editor_property("lod_group",ue.TextureGroup.TEXTUREGROUP_UI)
    texture.set_editor_property("mip_gen_settings",ue.TextureMipGenSettings.TMGS_NO_MIPMAPS)
    assert ue.EditorAssetLibrary.save_loaded_asset(texture,False)
    ue.log("SPARROW " + name)
