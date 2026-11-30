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
| `$757F2` | `DAT_000757f2` | `Player *` |
| `$76C4C` | `DAT_00076c4c` | `Item *` |
| `$76E8C` | `DAT_00076e8c` | `Player *` |
| `$77A3E` | `DAT_00077a3e` | `Item *` |
| `$77AE4` | `SheetPlayer` | `Player *` |
| `$77D86` | `DAT_00077d86` | `Item *` |
| `$77D90` | `DAT_00077d90` | `Item *` |

## `AbilityScore` ($2 byte)

Ability score: base (permanent) and current value, as in the Krynn games (CoK/DKK).

| Offset | Tipo | Campo | Significato |
|---|---|---|---|
| `$00` | `UBYTE` | `base` | base value |
| `$01` | `UBYTE` | `current` | current value |

## `SpellInfo` ($10 byte)

Spell descriptor (SpellTable, DATA $72726): 16 bytes per spell id.

| Offset | Tipo | Campo | Significato |
|---|---|---|---|
| `$00` | `UBYTE` | `spell_class` | class of the spell (0 cleric, 1 druid, 2 magic-user, ...) |
| `$01` | `UBYTE` | `spell_level` | level 1..9; memorizing costs 15 minutes per level |

## `Effect` ($A byte)

Effect/ability on a character ($0A bytes, pool DATA $775A2; list from Player.effects through next), as in DKK.

| Offset | Tipo | Campo | Significato |
|---|---|---|---|
| `$00` | `UBYTE` | `type` | type of the effect (code of the handler) |
| `$02` | `UWORD` | `duration` | remaining duration; 0 = permanent |
| `$04` | `UBYTE` | `param` | parameter/level of the effect |
| `$05` | `UBYTE` | `call_on_remove` | flag: on removal it first calls the handler |
| `$06` | `Effect *` | `next` | next effect |

## `Item` ($46 byte)

An item owned by a character ($46 bytes, pool DATA $76AE0; list through next).

| Offset | Tipo | Campo | Significato |
|---|---|---|---|
| `$00` | `char[42]` | `name` | name of the item (up to 41 characters + NUL) |
| `$2A` | `Item *` | `next` | next item of the same owner |
| `$2E` | `UBYTE` | `type` | item type; $27/$28 scrolls, 'I' container of spell items |
| `$30` | `UBYTE[3]` | `name_word` | words of the name (indexes into the item name words), as in DKK |
| `$33` | `BYTE` | `bonus` | magic bonus (+n) of the item |
| `$34` | `BYTE` | `save_bonus` | saving throw bonus, added to Player.save_bonus when readied |
| `$35` | `UBYTE` | `readied` | non zero: item readied (passive effects active) |
| `$36` | `UBYTE` | `ident_flags` | bits 0..2: unidentified name words |
| `$37` | `UBYTE` | `cursed` | cursed item |
| `$38` | `UWORD` | `weight` | unit weight (1 for a gem) |
| `$3A` | `UBYTE` | `quantity` | identical pieces grouped |
| `$3C` | `UWORD` | `value` | value (a gem kept as an item: twice its value in gold) |
| `$3E` | `UBYTE[4]` | `spell_slot` | [1..3]: spells of a scroll (spell id \| $80 = to be scribed); on a magic item [1] charges, [2] spell, [3] effect type (bit 7 passive) |
| `$42` | `Item *` | `contents` | next item inside a container |

## `CombatTurn` ($1A byte)

Combat turn block of a combatant (Player.turn, $1A bytes, pool DATA $75F30); same role as the DKK CombatTurn.

| Offset | Tipo | Campo | Significato |
|---|---|---|---|
| `$00` | `UBYTE` | `spell` | spell being prepared (set by BeginCasting) |
| `$04` | `WORD` | `initiative` | initiative of the round; <= 0: turn over |
| `$0B` | `UBYTE` | `facing` | facing of the combatant (direction 0..7) |
| `$0C` | `Player *` | `target` | target of the turn |
| `$10` | `UBYTE` | `rounds_below_zero` | rounds spent dying (reset by BandageDying) |
| `$15` | `UBYTE` | `not_party` | non zero: combatant beyond the party members (DKK) |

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
| `$4C` | `UWORD` | `w_04c` | word (16 uses) |
| `$4E` | `UWORD` | `w_04e` | word (8 uses) |
| `$50` | `UWORD` | `w_050` | word (8 uses) |
| `$52` | `UWORD` | `age` | age in years (sheet: "%d years") |
| `$56` | `UWORD` | `encumbrance` | encumbrance (sheet: Encumbrance) |
| `$58` | `UBYTE` | `race` | race: Elf, Half-Elf, Dwarf, Gnome, Halfling, Human, Monster (DATA $7320A) |
| `$59` | `UBYTE` | `char_class` | class or class combination (names DATA $731C2) |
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
| `$81` | `UBYTE` | `hp_max` | maximum hit points (healing stops here) |
| `$82` | `UBYTE` | `combat_size` | shape/size on the combat map (bits 0-2, > 1 large) |
| `$83` | `UBYTE[5]` | `saving_throw` | saving throws, 5 kinds (d20 + bonus >= value saves; FUN_22e88) |
| `$88` | `UBYTE` | `movement_base` | base movement, copied into movement |
| `$89` | `UBYTE` | `highest_level` | highest level (hit dice) |
| `$8A` | `UBYTE` | `dual_class_level` | level of the former class when a human changed class: it works again once the new class goes beyond (FormerClassActive) |
| `$93` | `UBYTE` | `control` | control: < $80 player character, >= $80 NPC/AI ($B3 charmed), as in CoK/DKK |
| `$96` | `UBYTE[7]` | `level_max` | highest level reached per class (before a level drain; raised with level) |
| `$9D` | `UBYTE[7]` | `level` | level per class (CL_*); sheet: Level |
| `$A4` | `UBYTE[7]` | `level_former` | levels of the former class of a dual-class human |
| `$AB` | `UBYTE[2]` | `attacks_base` | base attacks per 2 rounds, attacks 1 and 2 (copied into attacks) |
| `$AD` | `UBYTE[2]` | `damage_dice_base` | base number of damage dice, attacks 1 and 2 |
| `$AF` | `UBYTE[2]` | `damage_sides_base` | base sides of the damage die, attacks 1 and 2 |
| `$B1` | `BYTE[2]` | `damage_bonus_base` | base damage bonus, attacks 1 and 2 |
| `$B3` | `UBYTE` | `armor_class_base` | encoded base armour class, copied into armor_class |
| `$B5` | `UBYTE` | `id` | identifier (set when the record is created), as CoK +$11C |
| `$B6` | `UBYTE` | `hp_max_prev` | maximum hit points before a level drain |
| `$B7` | `UBYTE` | `weapon_mask` | usable weapons: sum of the class masks (DATA $71E7A) |
| `$B8` | `UBYTE` | `hp_base` | maximum hit points without the constitution bonus |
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
| `$CC` | `UBYTE[141]` | `memorized` | memorized spells: spell id \| $80 = selected, still to be memorized |
| `$159` | `UBYTE[16]` | `known_spells` | spells known: bit (n-1) % 8 of byte (n-1) / 8 for spell n (DATA $721A8 bit table) |
| `$169` | `UBYTE[27]` | `spells_per_level` | spells that can be memorized: [class * 9 + level - 1] |
| `$184` | `UBYTE` | `active` | non zero: active/standing (rests, memorizes spells); as CoK +$198 |
| `$185` | `UBYTE` | `auto_control` | automatic control in combat (1 = AI); as CoK +$19A |
| `$186` | `UBYTE` | `thac0` | encoded current THAC0 (60 - THAC0; sheet: THAC0) |
| `$187` | `UBYTE` | `armor_class` | encoded current armour class (sheet: Armor Class) |
| `$189` | `UBYTE[2]` | `attacks` | attacks per 2 rounds this round, attacks 1 and 2 |
| `$18B` | `UBYTE[2]` | `damage_dice` | number of damage dice, attacks 1 and 2 (sheet: Damage %dd%s) |
| `$18D` | `UBYTE[2]` | `damage_sides` | sides of the damage die, attacks 1 and 2 |
| `$18F` | `BYTE[2]` | `damage_bonus` | damage bonus (signed), attacks 1 and 2 |
| `$191` | `UBYTE` | `hp` | current hit points |
| `$192` | `UBYTE` | `movement` | current movement (sheet: Movement) |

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
