"""Regenerate only the three original Guardian duel cues in /Game/RPG/Boss."""
import math
import os
import random
import struct
import wave
import unreal

rate = 44100
rng = random.Random(1215)
tools = unreal.AssetToolsHelpers.get_asset_tools()


def render(name, duration, pitches, bass, air):
    # Short, individually delayed ice resonances over a descending impact and filtered wind.
    chimes = [(hz, rng.uniform(.012, duration * .35) if i else 0, rng.uniform(6, 14))
              for i, hz in enumerate(pitches)]
    data = []
    wind = 0.0
    for i in range(int(duration * rate)):
        t = i / rate
        wind = .82 * wind + .18 * rng.uniform(-1, 1)
        sound = air * wind * math.sin(math.pi * t / duration) ** 2
        sound += bass * math.sin(math.tau * (102*t - 52*t*t)) * math.exp(-8*t)
        for hz, start, decay in chimes:
            age = t - start
            if age >= 0:
                sound += .17 * math.sin(math.tau * hz * age) * math.exp(-age*decay)
        data.append(sound * min(1, (duration - t) * 20))
    gain = 25000 / max(abs(v) for v in data)
    path = os.path.join(unreal.Paths.project_saved_dir(), name + '.wav')
    with wave.open(path, 'wb') as out:
        out.setparams((1, 2, rate, 0, 'NONE', 'not compressed'))
        out.writeframes(b''.join(struct.pack('<h', round(s * gain)) for s in data))
    task = unreal.AssetImportTask()
    for key, value in dict(filename=path, destination_path='/Game/RPG/Boss',
                           destination_name=name, automated=True, replace_existing=True, save=True).items():
        task.set_editor_property(key, value)
    tools.import_asset_tasks([task])
    if not unreal.load_asset('/Game/RPG/Boss/' + name):
        raise RuntimeError('Duel sound import failed ' + name)


render('S_DuelParry', .58, [1320, 2126, 2913, 3850], .29, .16)
render('S_DuelRush', .32, [], 0, 1)
render('S_DuelShatter', .94, [640, 1180, 1501, 2206, 2570, 2853, 3536, 4300, 5500], .72, .35)
