"""Add/update only the named quest actors; preserve the rest of the adventure map."""
import unreal
MAP = '/Game/Maps/RPG_Adventure'
unreal.EditorLevelLibrary.load_level(MAP)
sub = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
existing = {a.get_actor_label(): a for a in sub.get_all_level_actors()}
cls = unreal.load_class(None, '/Script/UnrealTPS.RPGQuestActor')
placements = [('Quest_Mira', (-250, -150, 5), True)] + [
    ('Quest_Herb_%02d' % (i+1), pos, False)
    for i, pos in enumerate([(2700,350,5),(3400,450,5),(4400,-400,5),
                              (5400,400,5),(6600,-450,5),(7600,450,5)])]
for label, pos, npc in placements:
    actor = existing.get(label)
    if actor and not isinstance(actor, cls):
        raise RuntimeError('Name collision: '+label)
    if not actor:
        actor = sub.spawn_actor_from_class(cls, unreal.Vector(*pos))
        actor.set_actor_label(label)
    actor.set_actor_location(unreal.Vector(*pos), False, False)
    actor.set_editor_property('quest_giver', npc)
    actor.set_editor_property('regrow_seconds', 60.0)
    actor.get_component_by_class(unreal.SkeletalMeshComponent).set_visibility(npc)
    for part in actor.get_components_by_class(unreal.StaticMeshComponent):
        part.set_visibility(not npc)
    label_comp = actor.get_component_by_class(unreal.TextRenderComponent)
    label_comp.set_text('MIRA  [F]' if npc else 'HERB  [F]')
    label_comp.set_relative_location(unreal.Vector(0,0,205 if npc else 70), False, False)
    unreal.log('Quest placed: '+label)
if not unreal.EditorLoadingAndSavingUtils.save_current_level():
    raise RuntimeError('Quest map save failed')
unreal.log('QUEST_CONTENT_READY: 1 NPC and 6 herbs')
