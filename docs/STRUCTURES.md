# Strutture dati

GENERATO da `tools/gen_structs.py` a partire da `tools/structs.json`.

Ricavate dall'uso nel codice (decompilato Ghidra, disassemblato, schermate
del gioco che stampano i campi) e confrontate con le strutture dei porting
Krynn (CoK/DKK). Gli offset sono quelli dell'originale; i byte non ancora
compresi sono membri `unk_XXX`, così il layout coincide sempre.
Definizioni C: `include/pod_structs.h`.

## Variabili globali tipate

| Indirizzo | Nome | Tipo |
|---|---|---|
| `$72726` | `SpellTable` | `SpellInfo[128]` |
| `$74E24` | `DAT_00074e24` | `Player *` |
| `$757A4` | `PartyList` | `Player *` |
| `$757A8` | `CurrentPlayer` | `Player *` |
| `$757AC` | `GameVars` | `GameVars *` |
| `$757F2` | `FirstSpellTarget` | `Player *` |
| `$76968` | `ItemTypes` | `ItemType *` |
| `$76C4C` | `TreasureItems` | `Item *` |
| `$76E8C` | `NewCharacter` | `Player *` |
| `$77A3E` | `DAT_00077a3e` | `Item *` |
| `$77AE4` | `SheetPlayer` | `Player *` |
| `$77D86` | `DAT_00077d86` | `Item *` |
| `$77D90` | `DAT_00077d90` | `Item *` |
| `$77F8A` | `GadgetTable` | `Gadget *` |

## `AbilityScore` ($2 byte)

Ability score: base (permanent) and current value, as in the Krynn games (CoK/DKK).

| Offset | Tipo | Campo | Significato |
|---|---|---|---|
| `$00` | `UBYTE` | `base` | base value |
| `$01` | `UBYTE` | `current` | current value |

## `SpellInfo` ($10 byte)

Spell descriptor (SpellTable, DATA $72726): 16 bytes per spell id, same layout as the DKK SpellInfo.

| Offset | Tipo | Campo | Significato |
|---|---|---|---|
| `$00` | `UBYTE` | `spell_class` | class of the spell (0 cleric, 1 druid, 2 magic-user, ...) |
| `$01` | `UBYTE` | `spell_level` | level 1..9; memorizing costs 15 minutes per level |
| `$02` | `UBYTE` | `range_base` | range: base ($FF: touch, attack roll needed) |
| `$03` | `UBYTE` | `range_per_level` | range: added per caster level |
| `$04` | `UBYTE` | `duration_base` | duration: base |
| `$05` | `UBYTE` | `duration_per_level` | duration: added per caster level |
| `$06` | `UBYTE` | `targeting` | targets: low nibble kind, high nibble size |
| `$07` | `UBYTE` | `target_choice` | choice of the target outside combat (0 combat only) |
| `$08` | `UBYTE` | `save_kind` | kind of saving throw and damage (0 no saving throw) |
| `$09` | `UBYTE` | `save_type` | saving throw (index of Player.saving_throw) |
| `$0A` | `UBYTE` | `effect` | effect added to the targets (0 none; ApplySpellEffect) |
| `$0B` | `UBYTE` | `combat_usable` | can be cast in combat (0 camp only) |
| `$0C` | `UBYTE` | `casting_time` | casting time (segments, /3 = delay) |
| `$0D` | `UBYTE` | `ai_level` | AI casts it only from this level |
| `$0E` | `UBYTE` | `ai_needs_target` | 0: no target needed by the AI |
| `$0F` | `UBYTE` | `area` | area size around the target (0 single target) |

## `Effect` ($A byte)

Effect/ability on a character ($0A bytes, pool DATA $775A2; list from Player.effects through next), as in DKK.

| Offset | Tipo | Campo | Significato |
|---|---|---|---|
| `$00` | `UBYTE` | `type` | type of the effect (code of the handler) |
| `$01` | `UBYTE` | `pad_01` | alignment byte before the word duration (as the DKK Effect) |
| `$02` | `UWORD` | `duration` | remaining duration; 0 = permanent |
| `$04` | `UBYTE` | `param` | parameter/level of the effect |
| `$05` | `UBYTE` | `call_on_remove` | flag: on removal it first calls the handler |
| `$06` | `Effect *` | `next` | next effect |

## `ItemType` ($10 byte)

Item type (ItemTypes, 128 x 16 bytes read from a file into the block pointed by DATA $76968): the DKK ItemType with byte damage fields.

| Offset | Tipo | Campo | Significato |
|---|---|---|---|
| `$00` | `UBYTE` | `slot` | kind / readied slot |
| `$01` | `UBYTE` | `hands` | hands needed (summed into Player.hands_used) |
| `$02` | `UBYTE` | `large_dice_count` | damage dice against large targets: number |
| `$03` | `UBYTE` | `large_dice_sides` | damage dice against large targets: sides |
| `$04` | `BYTE` | `large_damage_bonus` | damage bonus against large targets |
| `$05` | `UBYTE` | `rate` | attacks per round |
| `$06` | `UBYTE` | `armor_class` | armour class given by the item |
| `$07` | `UBYTE` | `damage_kind` | damage kind |
| `$08` | `UBYTE` | `unused_flag` | as the DKK ItemType unused_flag; only copied with the record (ResolveAttack), never tested |
| `$09` | `UBYTE` | `dice_count` | damage dice: number (into Player.damage_dice) |
| `$0A` | `UBYTE` | `dice_sides` | damage dice: sides |
| `$0B` | `BYTE` | `damage_bonus` | damage bonus |
| `$0C` | `UBYTE` | `range` | range (< 2 melee) |
| `$0D` | `UBYTE` | `class_mask` | classes that can use it (tested against Player.weapon_mask) |
| `$0E` | `UBYTE` | `weapon_flags` | weapon flags (1, 2, 4, 8 missile, $10, $80) |
| `$0F` | `UBYTE` | `pad_0f` | alignment byte at the end of the record |

## `Item` ($46 byte)

An item owned by a character ($46 bytes, pool DATA $76AE0; list through next).

| Offset | Tipo | Campo | Significato |
|---|---|---|---|
| `$00` | `char[42]` | `name` | name of the item (up to 41 characters + NUL) |
| `$2A` | `Item *` | `next` | next item of the same owner |
| `$2E` | `UBYTE` | `type` | item type; $27/$28 scrolls, 'I' container of spell items |
| `$2F` | `UBYTE` | `pad_2f` | alignment byte before name_word (as the DKK Item) |
| `$30` | `UBYTE[3]` | `name_word` | words of the name (indexes into the item name words), as in DKK |
| `$33` | `BYTE` | `bonus` | magic bonus (+n) of the item |
| `$34` | `BYTE` | `save_bonus` | saving throw bonus, added to Player.save_bonus when readied |
| `$35` | `UBYTE` | `readied` | non zero: item readied (passive effects active) |
| `$36` | `UBYTE` | `ident_flags` | bits 0..2: unidentified name words |
| `$37` | `UBYTE` | `cursed` | cursed item |
| `$38` | `UWORD` | `weight` | unit weight (1 for a gem) |
| `$3A` | `UBYTE` | `quantity` | identical pieces grouped |
| `$3B` | `UBYTE` | `pad_3b` | alignment byte before the word value (as the DKK Item) |
| `$3C` | `UWORD` | `value` | value (a gem kept as an item: twice its value in gold) |
| `$3E` | `UBYTE[4]` | `spell_slot` | [1..3]: spells of a scroll (spell id \| $80 = to be scribed); on a magic item [1] charges, [2] spell, [3] effect type (bit 7 passive) |
| `$42` | `Item *` | `contents` | next item inside a container |

## `CombatTurn` ($1A byte)

Combat turn block of a combatant (Player.turn, $1A bytes, pool DATA $75F30): same layout as the DKK CombatTurn up to +$17.

| Offset | Tipo | Campo | Significato |
|---|---|---|---|
| `$00` | `UBYTE` | `spell` | spell being prepared (set by BeginCasting) |
| `$01` | `UBYTE` | `can_cast` | can cast spells (cleared when attacking) |
| `$02` | `UBYTE` | `can_use_items` | can use items |
| `$03` | `UBYTE` | `pad_03` | alignment byte before the word initiative (as the DKK CombatTurn) |
| `$04` | `WORD` | `initiative` | initiative of the round; <= 0: turn over |
| `$06` | `UBYTE` | `attack_index` | current attack (1..2, index into Player.attacks) |
| `$07` | `UBYTE` | `sweep_attacks` | sweep attacks available |
| `$08` | `UBYTE` | `movement_left` | movement points left in the turn (shown / 2) |
| `$09` | `UBYTE` | `guarding` | on guard (attacks whoever comes close) |
| `$0A` | `UBYTE` | `has_attacked` | has already attacked in the round |
| `$0B` | `UBYTE` | `facing` | facing of the combatant (direction 0..7) |
| `$0C` | `Player *` | `target` | target of the turn |
| `$10` | `UBYTE` | `rounds_below_zero` | rounds spent dying (reset by BandageDying) |
| `$11` | `UBYTE` | `attacks_received` | attacks received in the round |
| `$12` | `UBYTE` | `forced_flee` | forced to flee (fear, confusion) |
| `$13` | `UBYTE` | `turned_undead` | Turn Undead already used in the combat |
| `$14` | `UBYTE` | `off_facing_sum` | sum (mod 8) of the off-facing eighths of the attacks |
| `$15` | `UBYTE` | `not_party` | non zero: combatant beyond the party members (DKK) |
| `$16` | `UBYTE` | `fleeing` | fleeing (morale) |
| `$17` | `UBYTE` | `step_deviation` | step deviation sequence (1..6) |
| `$18` | `UBYTE` | `initialised` | set to 1 by InitCombatants; never read |
| `$19` | `UBYTE` | `pad_19` | alignment byte at the end of the record |

## `Player` ($194 byte)

Party member or combatant in memory ($194 bytes, pool DATA $772D2; copied as 100 longs + 1 word). The party is a list from PartyList; CurrentPlayer is the selected member. Name at $60 and abilities at $70 as in the .PC save files (HOPE.pc).

| Offset | Tipo | Campo | Significato |
|---|---|---|---|
| `$00` | `Player *` | `next` | next party member / combatant |
| `$04` | `Effect *` | `effects` | effects on the character (added by AddEffect) |
| `$08` | `Item *` | `items` | items carried |
| `$0C` | `Item *[13]` | `readied` | readied items per slot (0 weapon: sheet row $15, 2: row $16) |
| `$40` | `CombatTurn *` | `turn` | combat turn block |
| `$44` | `ULONG` | `experience` | experience points (sheet: Experience) |
| `$48` | `ULONG` | `experience_max` | experience before a level drain (restored into experience) |
| `$4C` | `UWORD` | `platinum` | platinum coins |
| `$4E` | `UWORD` | `gems` | gems (appraised by AppraiseGems) |
| `$50` | `UWORD` | `jewelry` | jewelry |
| `$52` | `UWORD` | `age` | age in years (sheet: "%d years") |
| `$54` | `UWORD` | `monster_xp` | experience given by the defeated monster (word); position as CoK +$13C, byte-swapped with the other words in the PC format |
| `$56` | `UWORD` | `encumbrance` | encumbrance (sheet: Encumbrance) |
| `$58` | `UBYTE` | `race` | race: Elf, Half-Elf, Dwarf, Gnome, Halfling, Human, Monster (DATA $7320A) |
| `$59` | `UBYTE` | `char_class` | class or class combination (names DATA $731C2) |
| `$5A` | `UBYTE` | `undead_type` | undead type (0 = not undead), row of the turn undead table DATA $70D96 |
| `$5B` | `UBYTE` | `import_9c` | copied from offset $9C of an imported character (ConvertImportCharacter); not used otherwise |
| `$5C` | `UBYTE` | `sex` | 0 male, 1 female (DATA $7324A) |
| `$5D` | `UBYTE` | `alignment` | alignment 0..8 (names DATA $73226) |
| `$5E` | `UBYTE` | `status` | 0 Okay, Animated, tempgone, Running, Unconscious, Dying, Dead, Petrified, ... (DATA $7325E) |
| `$5F` | `UBYTE` | `combat_side` | side in combat (0 party, 1 opponents), compared with the target's |
| `$60` | `char[16]` | `name` | name (15 characters + NUL) |
| `$70` | `AbilityScore[6]` | `ability` | STR INT WIS DEX CON CHA (AB_*): base, current |
| `$7C` | `UBYTE` | `exc_strength` | exceptional strength 18/xx (with ability[AB_STR] == 18) |
| `$7D` | `UBYTE` | `exc_strength_base` | base exceptional strength |
| `$7E` | `UBYTE` | `rest_flag` | 0, 4 or 6: what resting will do |
| `$7F` | `UBYTE` | `thac0_base` | encoded base THAC0 (60 - THAC0), copied into thac0 |
| `$80` | `UBYTE` | `cure_disease_uses` | paladin: Cure Disease uses left (CanCureDisease, PaladinCureDisease) |
| `$81` | `UBYTE` | `hp_max` | maximum hit points (healing stops here) |
| `$82` | `UBYTE` | `combat_size` | shape/size on the combat map (bits 0-2, > 1 large) |
| `$83` | `UBYTE[5]` | `saving_throw` | saving throws, 5 kinds (d20 + bonus >= value saves; FUN_22e88) |
| `$88` | `UBYTE` | `movement_base` | base movement, copied into movement |
| `$89` | `UBYTE` | `highest_level` | highest level (hit dice) |
| `$8A` | `UBYTE` | `dual_class_level` | level of the former class when a human changed class: it works again once the new class goes beyond (FormerClassActive) |
| `$8B` | `UBYTE[8]` | `thief_skill` | thief skills (by position, as CoK +$E0; copied by ConvertImportCharacter) |
| `$93` | `UBYTE` | `control` | control: < $80 player character, >= $80 NPC/AI ($B3 charmed), as in CoK/DKK |
| `$94` | `UBYTE` | `npc_share` | NPC share of the treasure (by position: after control, as CoK +$ED) |
| `$95` | `UBYTE` | `import_9d` | copied from offset $9D of an imported character; not used otherwise |
| `$96` | `UBYTE[7]` | `level_max` | highest level reached per class (before a level drain; raised with level) |
| `$9D` | `UBYTE[7]` | `level` | level per class (CL_*); sheet: Level |
| `$A4` | `UBYTE[7]` | `level_former` | levels of the former class of a dual-class human |
| `$AB` | `UBYTE[2]` | `attacks_base` | base attacks per 2 rounds, attacks 1 and 2 (copied into attacks) |
| `$AD` | `UBYTE[2]` | `damage_dice_base` | base number of damage dice, attacks 1 and 2 |
| `$AF` | `UBYTE[2]` | `damage_sides_base` | base sides of the damage die, attacks 1 and 2 |
| `$B1` | `BYTE[2]` | `damage_bonus_base` | base damage bonus, attacks 1 and 2 |
| `$B3` | `UBYTE` | `armor_class_base` | encoded base armour class, copied into armor_class |
| `$B4` | `UBYTE` | `str_bonus_applies` | applies the strength bonuses (by position: between base AC and id, as CoK +$11B) |
| `$B5` | `UBYTE` | `id` | identifier (set when the record is created), as CoK +$11C |
| `$B6` | `UBYTE` | `hp_max_prev` | maximum hit points before a level drain |
| `$B7` | `UBYTE` | `weapon_mask` | usable weapons: sum of the class masks (DATA $71E7A) |
| `$B8` | `UBYTE` | `hp_base` | maximum hit points without the constitution bonus |
| `$B9` | `UBYTE` | `import_ed` | copied from offset $ED of an imported character; not used otherwise |
| `$BA` | `UBYTE` | `import_ee` | copied from offset $EE of an imported character; not used otherwise |
| `$BB` | `UBYTE` | `icon_head` | icon head part (0..$0D) |
| `$BC` | `UBYTE` | `icon_body` | icon body figure (> 31: special icons) |
| `$BD` | `UBYTE` | `icon_slot` | slot of the combat icons (0..7) |
| `$BE` | `UBYTE` | `icon_size` | icon size (1 small, 2 large) |
| `$BF` | `UBYTE[6]` | `icon_colour` | icon colours |
| `$C5` | `UBYTE` | `creature_flags` | creature type flags (bits used by effects and spells) |
| `$C6` | `UBYTE` | `creature_flags2` | more creature flags (bit 3, bit 1) |
| `$C7` | `UBYTE` | `item_count` | number of items owned (max 16) |
| `$C8` | `UBYTE` | `hands_used` | hands used by the readied items (item type table +1) |
| `$C9` | `BYTE` | `save_bonus` | saving throw bonus: sum of Item.save_bonus of the readied items |
| `$CA` | `UBYTE` | `magic_resistance` | magic resistance in % (> 100: spells always fail); just before status as CoK +$196 |
| `$CB` | `UBYTE` | `can_advance_level` | non zero: enough experience to train (CanAdvanceLevel); PrintPlayerName shows it in another colour |
| `$CC` | `UBYTE[141]` | `memorized` | memorized spells: spell id \| $80 = selected, still to be memorized |
| `$159` | `UBYTE[16]` | `known_spells` | spells known: bit (n-1) % 8 of byte (n-1) / 8 for spell n (DATA $721A8 bit table) |
| `$169` | `UBYTE[27]` | `spells_per_level` | spells that can be memorized: [class * 9 + level - 1] |
| `$184` | `UBYTE` | `active` | non zero: active/standing (rests, memorizes spells); as CoK +$198 |
| `$185` | `UBYTE` | `auto_control` | automatic control in combat (1 = AI); as CoK +$19A |
| `$186` | `UBYTE` | `thac0` | encoded current THAC0 (60 - THAC0; sheet: THAC0) |
| `$187` | `UBYTE` | `armor_class` | encoded current armour class (sheet: Armor Class) |
| `$188` | `UBYTE` | `armor_class_rear` | encoded AC from behind (without dexterity and shield, RecalcStats); attacks from behind use it |
| `$189` | `UBYTE[2]` | `attacks` | attacks per 2 rounds this round, attacks 1 and 2 |
| `$18B` | `UBYTE[2]` | `damage_dice` | number of damage dice, attacks 1 and 2 (sheet: Damage %dd%s) |
| `$18D` | `UBYTE[2]` | `damage_sides` | sides of the damage die, attacks 1 and 2 |
| `$18F` | `BYTE[2]` | `damage_bonus` | damage bonus (signed), attacks 1 and 2 |
| `$191` | `UBYTE` | `hp` | current hit points |
| `$192` | `UBYTE` | `movement` | current movement (sheet: Movement) |
| `$193` | `UBYTE` | `pad_193` | alignment byte at the end of the record |

## `GameVars` ($402 byte)

Game state block saved with the game ($400 bytes from GameVars + 1: GameVars points one byte before it, the ECL variables are 1-based). ECL variable N is GameVars + N; the variables $10 (party detects magic), $11/$23 (facing), $2D (square flags), $32 (wall ahead), $34/$35 (x, y) are computed by EclReadVar instead.

| Offset | Tipo | Campo | Significato |
|---|---|---|---|
| `$02` | `UBYTE` | `no_magic` | non zero: spells cannot be cast here (CanUseMagicHere, combat menu, AI) |
| `$05` | `UBYTE` | `clock_fraction` | clock: units below the minute (carry at 10; carry table DATA $71DD2) |
| `$06` | `UBYTE` | `minutes` | clock: minutes, units |
| `$07` | `UBYTE` | `minutes_tens` | clock: minutes, tens |
| `$08` | `UBYTE` | `hours` | clock: hours |
| `$09` | `UBYTE` | `days` | clock: days (carry at 30) |
| `$0A` | `UBYTE` | `months` | clock: months (carry at 12) |
| `$0B` | `UBYTE` | `years` | clock: last unit (carry at 100: the party ages one year, CarryTimeUnits) |
| `$0F` | `UBYTE` | `turn_undead_penalty` | subtracted from the cleric level in TurnUndead |
| `$12` | `UBYTE` | `game_speed` | game speed (message delays: WaitGameSpeed) |
| `$13` | `UBYTE` | `area_map_request` | area map to load (EclLoadFiles, LoadSavedGame -> LoadAreaMap) |
| `$15` | `UBYTE` | `monsters_removed` | counter of the monsters removed from the combat (RemoveCombatMonsters) |
| `$17` | `UBYTE` | `overland_prev_x` | overland map: previous column |
| `$18` | `UBYTE` | `overland_prev_y` | overland map: previous row |
| `$19` | `UBYTE` | `flags` | bit 0: search mode (status line) |
| `$1A` | `UBYTE` | `hide_coords` | non zero: the status line does not show x,y |
| `$1C` | `BYTE` | `party_movement_bonus` | added to the movement of the party members in combat (ComputeMovement; minimum 1) |
| `$1E` | `UBYTE` | `no_monster_loot` | 1: the monsters' items are not collected after the combat |
| `$1F` | `UBYTE` | `no_combat_xp` | non zero: no experience after the combat (AwardExperience) |
| `$20` | `UBYTE` | `party_count` | members in the party (max 8) |
| `$21` | `UBYTE` | `left_area` | set when a step leaves the 16x16 area |
| `$22` | `UBYTE` | `dungeon_area` | 1: dungeon area (3D view, facing in 4 steps for ECL var $11, dungeon combat backdrop) |
| `$24` | `UBYTE` | `full_frame` | 1 on the overland map: full-screen picture frame instead of the party list (DrawPictureFrame) |
| `$25` | `UBYTE` | `overland_x` | overland map: column (0..37) |
| `$26` | `UBYTE` | `overland_y` | overland map: row |
| `$27` | `UBYTE` | `difficulty` | difficulty level (DifficultyMenu; 3 at start; used by AttackRoll) |
| `$28` | `UBYTE` | `shop_price_mode` | price calculation of the shop (1: value / 16) |
| `$29` | `UBYTE` | `div_remainder` | remainder of the last ECL DIVIDE (EclArithmetic) |
| `$2B` | `UBYTE` | `rest_encounter_period` | rest intervals between encounter checks (0 = none) |
| `$2C` | `UBYTE` | `rest_encounter_chance` | chance in % of an encounter at each check while resting |
| `$2E` | `UBYTE` | `surprised_sides` | bit (combat_side + 1) set: that side is surprised, initiative -6 |
| `$37` | `UBYTE` | `encounter_distance` | distance of the encounter (EclApproach decrements it) |
| `$38` | `UBYTE` | `encounter_distance_start` | starting distance of the encounter (EclSetupMonster) |
| `$39` | `UBYTE` | `print_colour` | text colour of EclPrint (0: 10); 11 at start |
| `$3A` | `UBYTE` | `area_style` | style of the area: frame (LoadFrame), big picture table DATA $71FA3, combat backdrop |
| `$C6` | `UBYTE` | `area_map` | id of the loaded area map (LoadAreaMap) |
| `$1A2` | `UBYTE` | `wilderness_terrain` | terrain kind of the wilderness combat map (GenerateWildernessMap) |

## `Gadget` ($20 byte)

User interface gadget (GadgetTable, $20 bytes each): the handler of its class receives the messages (1 draw, 2 click, ...).

| Offset | Tipo | Campo | Significato |
|---|---|---|---|
| `$00` | `ULONG` | `handler` | message handler (function) |
| `$04` | `ULONG` | `callback` | callback of the owner (function) |
| `$08` | `ULONG` | `value` | pointer to the value it edits |
| `$0C` | `ULONG` | `text` | pointer to the label text (message $27 sets it and marks the gadget to redraw) |
| `$10` | `WORD` | `x` | left (virtual coordinates) |
| `$12` | `WORD` | `y` | top |
| `$14` | `WORD` | `pointer_image` | mouse pointer shown over the gadget (0: default; UpdateGadgetPointer, WaitGadgetEvent) |
| `$16` | `WORD` | `width` | width |
| `$18` | `WORD` | `height` | height |
| `$1A` | `UWORD` | `image` | image / text attribute |
| `$1C` | `UBYTE` | `flags` | $80 to be redrawn, $40 vertical, bits 0..3 state |
| `$1D` | `UBYTE` | `hotkey` | hotkey of the gadget (HotkeyMatches) |
| `$1E` | `UBYTE` | `hotkey2` | second hotkey (HotkeyMatches) |
| `$1F` | `UBYTE` | `colour` | colour (0: $F0 default) |

## Costanti

| Nome | Valore | Significato |
|---|---|---|
| `AB_STR` | 0 | Player.ability[]: strength |
| `AB_INT` | 1 | intelligence |
| `AB_WIS` | 2 | wisdom |
| `AB_DEX` | 3 | dexterity |
| `AB_CON` | 4 | constitution |
| `AB_CHA` | 5 | charisma |
| `CL_CLERIC` | 0 | Player.level[]: cleric |
| `CL_KNIGHT` | 1 | (unused in PoD) |
| `CL_FIGHTER` | 2 | fighter |
| `CL_PALADIN` | 3 | paladin |
| `CL_RANGER` | 4 | ranger |
| `CL_MAGE` | 5 | magic-user |
| `CL_THIEF` | 6 | thief |
| `EF_BLESSED` | 1 | effect $01: "Blessed" (EffectNames, DATA $71FA8) |
| `EF_CURSED` | 2 | effect $02: "Cursed" (EffectNames, DATA $71FA8) |
| `EF_HARRASSED_BY_SNAKES` | 3 | effect $03: "Harrassed by Snakes" (EffectNames, DATA $71FA8) |
| `EF_DISPELLING_EVIL` | 4 | effect $04: "Dispelling Evil" (EffectNames, DATA $71FA8) |
| `EF_DETECTING_MAGIC` | 5 | effect $05: "Detecting Magic" (EffectNames, DATA $71FA8) |
| `EF_IMMUNE_TO_ELECTRICITY` | 6 | effect $06: "Immune to Electricity" (EffectNames, DATA $71FA8) |
| `EF_PROTECTED_FROM_EVIL` | 8 | effect $08: "Protected from Evil" (EffectNames, DATA $71FA8) |
| `EF_PROTECTED_FROM_GOOD` | 9 | effect $09: "Protected from Good" (EffectNames, DATA $71FA8) |
| `EF_RESISTANT_TO_COLD` | 10 | effect $0A: "Resistant to Cold" (EffectNames, DATA $71FA8) |
| `EF_CHARMED` | 11 | effect $0B: "Charmed" (EffectNames, DATA $71FA8) |
| `EF_ENLARGED` | 12 | effect $0C: "Enlarged" (EffectNames, DATA $71FA8) |
| `EF_BARKSKIN` | 13 | effect $0D: "Barkskin" (EffectNames, DATA $71FA8) |
| `EF_FRIENDLY` | 14 | effect $0E: "Friendly" (EffectNames, DATA $71FA8) |
| `EF_SLOW_POISON` | 15 | effect $0F: "Slow Poison" (EffectNames, DATA $71FA8) |
| `EF_READING_MAGIC` | 16 | effect $10: "Reading Magic" (EffectNames, DATA $71FA8) |
| `EF_SHIELDED` | 17 | effect $11: "Shielded" (EffectNames, DATA $71FA8) |
| `EF_ABLE_TO_FIND_TRAPS` | 19 | effect $13: "Able to Find Traps" (EffectNames, DATA $71FA8) |
| `EF_FIRE_RESISTANT_SPELL` | 20 | effect $14: "Fire Resistant (spell)" (EffectNames, DATA $71FA8) |
| `EF_SILENCED` | 21 | effect $15: "Silenced" (EffectNames, DATA $71FA8) |
| `EF_CARRIES_SPIRITUAL_HAMMER` | 23 | effect $17: "Carries Spiritual Hammer" (EffectNames, DATA $71FA8) |
| `EF_SEES_INVISIBLE` | 24 | effect $18: "Sees Invisible" (EffectNames, DATA $71FA8) |
| `EF_INVISIBLE_SPELL` | 25 | effect $19: "Invisible (spell)" (EffectNames, DATA $71FA8) |
| `EF_BEFUDDLED` | 27 | effect $1B: "Befuddled" (EffectNames, DATA $71FA8) |
| `EF_DUPLICATED` | 28 | effect $1C: "Duplicated" (EffectNames, DATA $71FA8) |
| `EF_WEAKENED` | 29 | effect $1D: "Weakened" (EffectNames, DATA $71FA8) |
| `EF_NAUSEATED` | 30 | effect $1E: "Nauseated" (EffectNames, DATA $71FA8) |
| `EF_HELPLESS` | 31 | effect $1F: "Helpless" (EffectNames, DATA $71FA8) |
| `EF_BLIND` | 33 | effect $21: "Blind" (EffectNames, DATA $71FA8) |
| `EF_DISEASED` | 34 | effect $22: "Diseased" (EffectNames, DATA $71FA8) |
| `EF_CONFUSED` | 35 | effect $23: "Confused" (EffectNames, DATA $71FA8) |
| `EF_ACCURSED` | 36 | effect $24: "Accursed" (EffectNames, DATA $71FA8) |
| `EF_BLINKING` | 37 | effect $25: "Blinking" (EffectNames, DATA $71FA8) |
| `EF_STRENGTHENED` | 38 | effect $26: "Strengthened" (EffectNames, DATA $71FA8) |
| `EF_HASTENED` | 39 | effect $27: "Hastened" (EffectNames, DATA $71FA8) |
| `EF_PROTECTED_FROM_NORMAL_MISSILES` | 41 | effect $29: "Protected from Normal Missiles" (EffectNames, DATA $71FA8) |
| `EF_SLOWED` | 42 | effect $2A: "Slowed" (EffectNames, DATA $71FA8) |
| `EF_PROTECTED_FROM_EVIL_10FT` | 45 | effect $2D: "Protected from Evil, 10' Radius" (EffectNames, DATA $71FA8) |
| `EF_PROTECTED_FROM_GOOD_10FT` | 46 | effect $2E: "Protected from Good, 10' Radius" (EffectNames, DATA $71FA8) |
| `EF_AFFECTED_BY_PRAYER` | 49 | effect $31: "Affected by Prayer" (EffectNames, DATA $71FA8) |
| `EF_FIRE_SHIELD_HOT_FLAMES` | 50 | effect $32: "Fire Shield, Hot flames" (EffectNames, DATA $71FA8) |
| `EF_HELD` | 52 | effect $34: "Held" (EffectNames, DATA $71FA8) |
| `EF_ASLEEP` | 53 | effect $35: "Asleep" (EffectNames, DATA $71FA8) |
| `EF_FIRE_SHIELD_COLD_FLAMES` | 54 | effect $36: "Fire Shield, Cold flames" (EffectNames, DATA $71FA8) |
| `EF_POISONED` | 55 | effect $37: "POISONED" (EffectNames, DATA $71FA8) |
| `EF_INVISIBLE_RING` | 56 | effect $38: "Invisible (ring)" (EffectNames, DATA $71FA8) |
| `EF_WITHIN_GLOBE_OF_INVULNERABILITY` | 57 | effect $39: "Within Globe of Invulnerability" (EffectNames, DATA $71FA8) |
| `EF_FIRE_RESISTANT_RING` | 61 | effect $3D: "Fire Resistant (ring)" (EffectNames, DATA $71FA8) |
| `EF_IN_MINOR_GLOBE_OF_INVULNERABILITY` | 63 | effect $3F: "In Minor Globe of Invulnerability" (EffectNames, DATA $71FA8) |
| `EF_MENTALLY_ENFEEBLED` | 68 | effect $44: "Mentally Enfeebled" (EffectNames, DATA $71FA8) |
| `EF_INVISIBLE_TO_ANIMALS` | 69 | effect $45: "Invisible to Animals" (EffectNames, DATA $71FA8) |
| `EF_MAGICALLY_HIGHLIGHTED` | 71 | effect $47: "Magically Highlighted" (EffectNames, DATA $71FA8) |
| `EF_IMMUNE_TO_DRAGON_BREATH` | 73 | effect $49: "Immune to Dragon Breath" (EffectNames, DATA $71FA8) |
| `EF_WEARING_MAGICAL_BOOTS` | 74 | effect $4A: "Wearing Magical Boots" (EffectNames, DATA $71FA8) |
| `EF_IMMUNE_TO_DISEASE` | 76 | effect $4C: "Immune to Disease" (EffectNames, DATA $71FA8) |
| `EF_CONFUSED_4D` | 77 | effect $4D: "Confused" (EffectNames, DATA $71FA8) |
| `EF_CARRYING_MAGICAL_STONE` | 78 | effect $4E: "Carrying Magical Stone" (EffectNames, DATA $71FA8) |
| `EF_WEARING_MAGICAL_CLOAK` | 89 | effect $59: "Wearing Magical Cloak" (EffectNames, DATA $71FA8) |
| `EF_IMMUNE_TO_FEAR` | 92 | effect $5C: "Immune to Fear" (EffectNames, DATA $71FA8) |
| `EF_IMMUNE_TO_FIRE` | 93 | effect $5D: "Immune to Fire" (EffectNames, DATA $71FA8) |
| `EF_IMMUNE_TO_COLD` | 98 | effect $62: "Immune To Cold" (EffectNames, DATA $71FA8) |
| `EF_STUNNED` | 106 | effect $6A: "STUNNED" (EffectNames, DATA $71FA8) |
| `EF_BERSERK` | 107 | effect $6B: "Berserk" (EffectNames, DATA $71FA8) |
| `EF_FRIGHTENED` | 111 | effect $6F: "FRIGHTENED" (EffectNames, DATA $71FA8) |
| `EF_GIANT_STRENGTH` | 113 | effect $71: "Giant Strength" (EffectNames, DATA $71FA8) |
| `EF_VORPAL_WEAPON` | 115 | effect $73: "vorpal weapon" (EffectNames, DATA $71FA8) |
| `EF_RESIST_FIRE_DRUID` | 119 | effect $77: "Resist Fire (Druid)" (EffectNames, DATA $71FA8) |
| `EF_FIRE_TOUCH` | 121 | effect $79: "Fire Touch" (EffectNames, DATA $71FA8) |
| `EF_IRON_SKIN` | 122 | effect $7A: "Iron Skin" (EffectNames, DATA $71FA8) |
| `EF_SHIELDED_BY_MIND_BLANK` | 123 | effect $7B: "Shielded by Mind Blank" (EffectNames, DATA $71FA8) |
| `GM_PARTY_MENU` | 0 | GameMode: party/load menu |
| `GM_SHOP` | 1 | GameMode: shop or temple |
| `GM_CAMP` | 2 | GameMode: camp |
| `GM_OVERLAND` | 3 | GameMode: overland map |
| `GM_EXPLORE` | 4 | GameMode: exploring an area (3D view) |
| `GM_COMBAT` | 5 | GameMode: combat |
| `GM_AFTER_COMBAT` | 6 | GameMode: after the combat (treasure) |
| `GM_VAULT` | 10 | GameMode: vault |
