#!/usr/bin/env python3
"""Names of the C source files and of the module headers.

The program is split into the modules of the original executable
(build/modmap.json, tools/modules.py: mNNNNN = start address).  Each module
gets a readable file name: by default the name of its largest named function
in snake_case, or the name given in OVERRIDES when the module holds several
subjects.  Result: tools/file_names.json (module -> name), used by
tools/ghidra2c.py for src/<name>.c and include/<name>.h.

Names are at most 24 characters, so that src/<name>_N.c stays within the
30-character limit of AmigaDOS file names.
"""
import json, os, re

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))

OVERRIDES = {
    'm10000': 'memorize_spells', 'm10eb0': 'party_spell_effects', 'm1120a': 'camp_options',
    'm12792': 'rest_time', 'm14846': 'combat_terrain', 'm1586c': 'place_combatants',
    'm175ee': 'ai_weapons', 'm18e30': 'resolve_attack', 'm1b466': 'combat_spell_targets',
    'm1c62c': 'icon_editor_head', 'm1cba4': 'icon_editor_body', 'm1cef4': 'icon_editor',
    'm1d9a4': 'new_character', 'm1fdf2': 'starting_items', 'm20714': 'ecl_variables',
    'm2121e': 'ecl_misc', 'm21c48': 'effect_events', 'm22cee': 'saving_throw',
    'm240e0': 'effects_misc', 'm2446a': 'spiritual_hammer', 'm24876': 'confusion_effect',
    'm24da8': 'effects_drain', 'm25344': 'petrifying_touch', 'm253be': 'intellect_drain',
    'm25920': 'effects_halve_damage', 'm259d0': 'effects_special', 'm26128': 'effects_charm',
    'm26678': 'changing_weapon', 'm26880': 'effect_handlers', 'm27030': 'disk_requests',
    'm283de': 'delete_character', 'm28748': 'item_stats', 'm292ca': 'combat_display',
    'm2a854': 'combatants_near', 'm2aad2': 'position_line', 'm2b408': 'spell_burst',
    'm2c418': 'screen_text', 'm2d128': 'text_input', 'm2ddc0': 'ecl_monsters',
    'm2e420': 'ecl_menus', 'm2ed08': 'ecl_combat', 'm2fdfa': 'adventure_loop',
    'm3060a': 'ecl_encounter_shop', 'm33fc6': 'list_box', 'm35fd8': 'import_character',
    'm374d8': 'find_in_area', 'm38396': 'menu_bar', 'm38cec': 'menu_choice',
    'm39e18': 'modify_stats', 'm3b3b8': 'encumbrance', 'm3c81c': 'explore_menu',
    'm3cfc4': 'mem_pool', 'm3d4be': 'pic_file', 'm3da24': 'show_3d_sprite',
    'm3db3a': 'combat_outcome', 'm40606': 'spell_cure_light', 'm40f08': 'spell_ray_enfeeblement',
    'm426f6': 'spell_inv_to_animals', 'm42c7c': 'spell_charm_mammal',
    'm42ee8': 'spell_cure_light_alt', 'm42f42': 'potion_extra_healing',
    'm432ac': 'spell_prot_from_fire', 'm4355e': 'spell_globe', 'm45728': 'spell_targets',
    'm46142': 'cast_spell', 'm4890a': 'combat_map', 'm4a374': 'temple_cures',
    'm4a61c': 'temple_heal', 'm4aa02': 'sky_ground', 'm4af88': 'draw_3d_view',
    'm4be16': 'dual_class', 'm4ceea': 'train_character', 'm4d9b6': 'vault',
    'm4e220': 'system_utils', 'm4e6aa': 'input_dialogs', 'm4fb90': 'disk_dir',
    'm4fe22': 'image_draw', 'm50a0e': 'translate_colours', 'm511f0': 'resource_groups',
    'm51f66': 'text_library', 'm525da': 'glib_insert', 'm52f3e': 'screen_blit',
    'm54424': 'blitter', 'm54ff0': 'mem_planes', 'm55b50': 'format_strings',
    'm56aee': 'dir_paths', 'm56eb6': 'audio_mouse', 'm5709c': 'sound_tone',
    'm574f8': 'gadget_handlers', 'm58d6a': 'slider', 'm59b56': 'console_input',
    'm5a2da': 'sasc_startup', 'm5a4ce': 'sasc_strings', 'm5a8d4': 'runtime_lib',
    'm5bb32': 'sound_driver_init', 'm5bcb0': 'sound_driver',
}


def snake(s):
    s = re.sub(r'(\d)([A-Z])', r'\1_\2', s)
    s = re.sub(r'(?<=[a-z])(?=[A-Z0-9])|(?<=[A-Z])(?=[A-Z][a-z])', '_', s).lower()
    return s.replace('3_d', '3d')


def main():
    mods = json.load(open(os.path.join(ROOT, 'build/modmap.json')))
    names = json.load(open(os.path.join(ROOT, 'tools/names.json')))
    size = {}
    for l in open(os.path.join(ROOT, 'build/ghidra_full/functions.txt')):
        m = re.match(r'0x([0-9a-f]+) (\S+) 0x([0-9a-f]+)-0x([0-9a-f]+)', l)
        if m:
            size[int(m.group(1), 16)] = int(m.group(4), 16) - int(m.group(3), 16)
    out, used = {}, {}
    for md in mods:
        fs = [int(x, 16) for x in md['functions']]
        named = [(size.get(f, 0), names['0x%x' % f]) for f in fs if '0x%x' % f in names]
        nm = OVERRIDES.get(md['name']) or (snake(max(named)[1]) if named else md['name'])
        if len(nm) > 24:
            raise SystemExit('%s: name too long: %s' % (md['name'], nm))
        if nm in used or nm.startswith('pod'):
            raise SystemExit('%s: name %s already used by %s' % (md['name'], nm, used.get(nm)))
        used[nm] = md['name']
        out[md['name']] = nm
    with open(os.path.join(ROOT, 'tools/file_names.json'), 'w') as f:
        json.dump(out, f, indent=1)
        f.write('\n')
    print('modules', len(out))


if __name__ == '__main__':
    main()
