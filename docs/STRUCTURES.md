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
| `$74E24` | `LoadTarget` | `Player *` |
| `$757A4` | `PartyList` | `Player *` |
| `$757A8` | `CurrentPlayer` | `Player *` |
| `$757AC` | `GameVars` | `GameVars *` |
| `$757F2` | `FirstSpellTarget` | `Player *` |
| `$76968` | `ItemTypes` | `ItemType *` |
| `$76C4C` | `TreasureItems` | `Item *` |
| `$76E8C` | `NewCharacter` | `Player *` |
| `$77A3E` | `ScrollBeingRead` | `Item *` |
| `$77AE4` | `SheetPlayer` | `Player *` |
| `$77D86` | `DualClassLine` | `Item *` |
| `$77D90` | `DualClassItem` | `Item *` |
| `$77F8A` | `GadgetTable` | `Gadget *` |

## `AbilityScore` ($2 byte)

Ability score: base (permanent) and current value, as in the Krynn games (CoK/DKK).

| Offset | Tipo | Campo | Significato |
|---|---|---|---|
| `$00` | `UBYTE` | `base` | permanent value (creation, training; Raise Dead lowers CON); RecomputeStat starts from it |
| `$01` | `UBYTE` | `current` | value in use: base changed by the effects (RecomputeStat); the rules read it |

## `SpellInfo` ($10 byte)

Spell descriptor (SpellTable, DATA $72726): 16 bytes per spell id, same layout as the DKK SpellInfo.

| Offset | Tipo | Campo | Significato |
|---|---|---|---|
| `$00` | `UBYTE` | `spell_class` | class of the spell (SPELLS_*: 0 cleric, 1 druid, 2 magic-user, 4 spell of an item) |
| `$01` | `UBYTE` | `spell_level` | level 1..9; memorizing costs 15 minutes per level |
| `$02` | `UBYTE` | `range_base` | range in squares: base ($FF: touch, needs an attack roll; range 1) |
| `$03` | `UBYTE` | `range_per_level` | range: added per caster level |
| `$04` | `UBYTE` | `duration_base` | duration in rounds (= minutes, Effect.duration): base (SpellDuration) |
| `$05` | `UBYTE` | `duration_per_level` | duration: added per caster level |
| `$06` | `UBYTE` | `targeting` | targets in combat: 0 the caster, 1..4 that many combatants ((value & 3) + 1), 5 creatures up to 2d4 hit dice, 8..14 an area of radius value - 8, 15 one combatant or an area of radius high nibble |
| `$07` | `UBYTE` | `target_choice` | targets outside combat (ChooseSpellTargets): 1 the caster, 2 a member the player picks, 3 the whole party; 0: combat only |
| `$08` | `UBYTE` | `save_kind` | what a successful saving throw does (SAVE_NEGATES, SAVE_HALVES; 0: no saving throw) |
| `$09` | `UBYTE` | `save_type` | which saving throw (SAVE_VS_*, index of Player.saving_throw) |
| `$0A` | `UBYTE` | `effect` | effect added to the targets (0 none; ApplySpellEffect) |
| `$0B` | `UBYTE` | `combat_usable` | can be cast in combat (0 camp only) |
| `$0C` | `UBYTE` | `casting_time` | casting time: / 3 is taken from the caster's initiative (BeginCasting); below 3 the spell goes off at once |
| `$0D` | `UBYTE` | `ai_preference` | preference of the AI: memorized spells are tried highest first (AiSortCombatSpells), and cast when 1d5 <= this (0: never) |
| `$0E` | `UBYTE` | `hits_enemies` | non zero: aimed at the caster's enemies; 0: at the caster's own side (the AI picks its targets there; a mirror image is not lost to it) |
| `$0F` | `UBYTE` | `area` | never read (the area comes from targeting) |

## `Effect` ($A byte)

Effect/ability on a character ($0A bytes, pool DATA $775A2; list from Player.effects through next), as in DKK.

| Offset | Tipo | Campo | Significato |
|---|---|---|---|
| `$00` | `UBYTE` | `type` | type of the effect (EF_*): index of EffectHandlers and EffectNames |
| `$01` | `UBYTE` | `pad_01` | alignment byte before the word duration (as the DKK Effect) |
| `$02` | `UWORD` | `duration` | remaining duration in minutes (a combat round is one minute: ExpireEffects); 0 = permanent |
| `$04` | `UBYTE` | `param` | parameter: usually the caster's level (Dispel Magic reads the low 5 bits; $FF: cannot be dispelled); some effects keep counters or sides here (breath uses, images, charm sides) |
| `$05` | `UBYTE` | `call_on_remove` | non zero: RemoveEffect first calls the handler with removing = 1 |
| `$06` | `Effect *` | `next` | next effect |

## `ItemType` ($10 byte)

Item type (ItemTypes, 128 x 16 bytes read from a file into the block pointed by DATA $76968): the DKK ItemType with byte damage fields.

| Offset | Tipo | Campo | Significato |
|---|---|---|---|
| `$00` | `UBYTE` | `slot` | slot where it is readied (RD_*, index of Player.readied; wands and staves share $0C) |
| `$01` | `UBYTE` | `hands` | hands needed (summed into Player.hands_used) |
| `$02` | `UBYTE` | `large_dice_count` | damage dice against large targets: number |
| `$03` | `UBYTE` | `large_dice_sides` | damage dice against large targets: sides |
| `$04` | `BYTE` | `large_damage_bonus` | damage bonus against large targets |
| `$05` | `UBYTE` | `rate` | attacks per 2 rounds with this missile weapon (ComputeAttacksThisRound; at least 2) |
| `$06` | `UBYTE` | `armor_class` | protection: bit 7 the item protects (ApplyItemProtection), bits 0-6 its armour value (0: only the magic bonus counts) |
| `$07` | `UBYTE` | `damage_kind` | damage kind: 0 or 1 halved by EF_RESISTS_BLUNT; bit 7 halved by EF_RESISTS_OTHER |
| `$08` | `UBYTE` | `unused_flag` | as the DKK ItemType unused_flag; only copied with the record (ResolveAttack), never tested |
| `$09` | `UBYTE` | `dice_count` | damage dice: number (into Player.damage_dice) |
| `$0A` | `UBYTE` | `dice_sides` | damage dice: sides |
| `$0B` | `BYTE` | `damage_bonus` | damage bonus (into Player.damage_bonus[0]; replaced by large_damage_bonus against a large target) |
| `$0C` | `UBYTE` | `range` | range in squares (< 2: melee) |
| `$0D` | `UBYTE` | `class_mask` | classes that can use it (tested against Player.weapon_mask) |
| `$0E` | `UBYTE` | `weapon_flags` | WF_*: $01 uses arrows, $02 dexterity to hit, $04 strength bonuses, $08 launcher, $10 thrown, $80 uses bolts |
| `$0F` | `UBYTE` | `pad_0f` | alignment byte at the end of the record |

## `Item` ($46 byte)

An item owned by a character ($46 bytes, pool DATA $76AE0; list through next).

| Offset | Tipo | Campo | Significato |
|---|---|---|---|
| `$00` | `char[42]` | `name` | name of the item (up to 41 characters + NUL) |
| `$2A` | `Item *` | `next` | next item of the same owner |
| `$2E` | `UBYTE` | `type` | item type (IT_*, index of ItemTypes); $27/$28 scrolls, 'I' bundle of scrolls (IT_BUNDLE) |
| `$2F` | `UBYTE` | `pad_2f` | alignment byte before name_word (as the DKK Item) |
| `$30` | `UBYTE[3]` | `name_word` | words of the name, indexes of ItemNameWords (shown last to first); a scroll's first word drops with each spell used, a bundle's second word is its count |
| `$33` | `BYTE` | `bonus` | magic bonus (+n) of the item |
| `$34` | `BYTE` | `save_bonus` | saving throw bonus, added to Player.save_bonus when readied |
| `$35` | `UBYTE` | `readied` | non zero: item readied (passive effects active) |
| `$36` | `UBYTE` | `ident_flags` | bits 0..2 set while name words 3..1 are still hidden (IDENT_NAME_WORDS) |
| `$37` | `UBYTE` | `cursed` | non zero: cursed: once readied it cannot be put away (Remove Curse unreadies it; the flag stays) |
| `$38` | `UWORD` | `weight` | unit weight (1 for a gem; a bundle: its count) |
| `$3A` | `UBYTE` | `quantity` | pieces in the stack (0: a single item that does not stack; weight counts once); a bundle: scrolls inside |
| `$3B` | `UBYTE` | `pad_3b` | alignment byte before the word value (as the DKK Item) |
| `$3C` | `UWORD` | `value` | value (a gem kept as an item: twice its value in gold) |
| `$3E` | `UBYTE[4]` | `spell_slot` | [1..3]: spells of a scroll (spell id \| $80 = to be scribed); on a magic item [1] charges, [2] spell, [3] power (bit 7 only while readied); [0] not used |
| `$42` | `Item *` | `contents` | chain of a bundle: the bundle points to its first item, each item to the next one |

## `CombatTurn` ($1A byte)

Combat turn block of a combatant (Player.turn, $1A bytes, pool DATA $75F30): same layout as the DKK CombatTurn up to +$17.

| Offset | Tipo | Campo | Significato |
|---|---|---|---|
| `$00` | `UBYTE` | `spell` | spell being prepared (set by BeginCasting) |
| `$01` | `UBYTE` | `can_cast` | can cast this round: has memorized spells and stands in no cloud (PrepareCombatTurn); cleared by a hit while casting, berserk, coughing, ... |
| `$02` | `UBYTE` | `can_use_items` | can use items this round: stands in no cloud (PrepareCombatTurn); cleared by coughing |
| `$03` | `UBYTE` | `pad_03` | alignment byte before the word initiative (as the DKK CombatTurn) |
| `$04` | `WORD` | `initiative` | initiative of the round (1d6 + dexterity bonus, -6 when surprised: PrepareCombatTurn); <= 0: turn over |
| `$06` | `UBYTE` | `attack_index` | current attack, 1 or 2 (index + 1 of Player.attacks); set to 2 each round, lowered to the last with blows left |
| `$07` | `UBYTE` | `sweep_attacks` | sweep attacks available (CombatSweep): never written, so always 0 and no sweep ever happens (CoK set the best fighter/knight/ranger level here each round; POD_FIX_BUGS does) |
| `$08` | `UBYTE` | `movement_left` | movement left in the turn, in half squares (ComputeMovement): a step costs 2 x the terrain cost, 3 x diagonally; shown / 2 |
| `$09` | `UBYTE` | `guarding` | on guard: attacks whoever comes close (cleared each round and after striking) |
| `$0A` | `UBYTE` | `has_attacked` | has already attacked in the round |
| `$0B` | `UBYTE` | `facing` | facing of the combatant (direction 0..7) |
| `$0C` | `Player *` | `target` | target of the turn |
| `$10` | `UBYTE` | `hp_below_zero` | hit points below zero of a dying combatant: the damage beyond 0 (UpdateDyingStatus), one more each round (EndCombatRound); dead above MAX_HP_BELOW_ZERO (0 when bandaged) |
| `$11` | `UBYTE` | `attacks_received` | attacks received in the round (RecordAttack); from 2 on an attacker may count as behind |
| `$12` | `UBYTE` | `forced_flee` | forced to flee (fear, confusion) |
| `$13` | `UBYTE` | `turned_undead` | times Turn Undead was used in the combat; allowed while below UndeadMonsterCount |
| `$14` | `UBYTE` | `off_facing_sum` | sum (mod 8) of the off-facing eighths of the attacks |
| `$15` | `UBYTE` | `not_party` | 1: not one of the party members (beyond GameVars.party_count: monsters, extra allies; InitCombatants) |
| `$16` | `UBYTE` | `fleeing` | fleeing this turn (CheckMorale: forced, or morale) |
| `$17` | `UBYTE` | `step_deviation` | row of StepTurns (1..6) turning the steps of a computer-moved combatant; changed at random and when blocked |
| `$18` | `UBYTE` | `initialised` | set to 1 by InitCombatants; never read |
| `$19` | `UBYTE` | `pad_19` | alignment byte at the end of the record |

## `Player` ($194 byte)

Party member or combatant in memory ($194 bytes, pool DATA $772D2; copied as 100 longs + 1 word). The party is a list from PartyList; CurrentPlayer is the selected member. Name at $60 and abilities at $70 as in the .PC save files (HOPE.pc).

| Offset | Tipo | Campo | Significato |
|---|---|---|---|
| `$00` | `Player *` | `next` | next party member / combatant |
| `$04` | `Effect *` | `effects` | effects on the character (added by AddEffect) |
| `$08` | `Item *` | `items` | items carried |
| `$0C` | `Item *[13]` | `readied` | readied items, by slot (RD_*: ItemType.slot) |
| `$40` | `CombatTurn *` | `turn` | combat turn block |
| `$44` | `ULONG` | `experience` | experience points (sheet: Experience) |
| `$48` | `ULONG` | `experience_max` | experience before a level drain (restored into experience) |
| `$4C` | `UWORD` | `platinum` | platinum coins |
| `$4E` | `UWORD` | `gems` | gems (appraised by AppraiseGems) |
| `$50` | `UWORD` | `jewelry` | jewelry |
| `$52` | `UWORD` | `age` | age in years (the sheet prints it with %d followed by the unit) |
| `$54` | `UWORD` | `monster_xp` | experience given by the defeated monster (word); position as CoK +$13C, byte-swapped with the other words in the PC format |
| `$56` | `UWORD` | `encumbrance` | weight carried: the items plus one per coin, gem and jewel (RecalcStats; sheet: Encumbrance) |
| `$58` | `UBYTE` | `race` | race: Elf, Half-Elf, Dwarf, Gnome, Halfling, Human, Monster (DATA $7320A) |
| `$59` | `UBYTE` | `char_class` | class or class combination (names DATA $731C2) |
| `$5A` | `UBYTE` | `undead_type` | undead type (0 = not undead), row of the turn undead table DATA $70D96 |
| `$5B` | `UBYTE` | `import_9c` | copied from offset $9C of an imported character (ConvertImportCharacter); not used otherwise |
| `$5C` | `UBYTE` | `sex` | 0 male, 1 female (DATA $7324A) |
| `$5D` | `UBYTE` | `alignment` | alignment 0..8 (names DATA $73226) |
| `$5E` | `UBYTE` | `status` | STATUS_*: 0 okay, 1 animated, 3 running, 4 unconscious, 5 dying, 6 dead, 7 petrified, 8 gone, 9 waiting, 10 removed (names DATA $7325E) |
| `$5F` | `UBYTE` | `combat_side` | side in combat (SIDE_PARTY 0, SIDE_MONSTERS 1; charms change it), compared with the target's |
| `$60` | `char[16]` | `name` | name (15 characters + NUL) |
| `$70` | `AbilityScore[6]` | `ability` | STR INT WIS DEX CON CHA (AB_*): base, current |
| `$7C` | `UBYTE` | `exc_strength` | exceptional strength 18/xx (with ability[AB_STR] == 18) |
| `$7D` | `UBYTE` | `exc_strength_base` | base exceptional strength |
| `$7E` | `UBYTE` | `study_prep_hours` | hours of preparation left before the selected spells are studied while resting: 4, or 6 for a spell above level 2 (PlayerMemorizeMinutes); one less every rest hour (RestHourlyStudyTick); 0: studying |
| `$7F` | `UBYTE` | `thac0_base` | encoded base THAC0 (60 - THAC0), copied into thac0 |
| `$80` | `UBYTE` | `cure_disease_uses` | paladin: Cure Disease uses left, 1 + level / 5 back each week (CanCureDisease, PaladinCureDisease) |
| `$81` | `UBYTE` | `hp_max` | maximum hit points (healing stops here) |
| `$82` | `UBYTE` | `combat_size` | size on the combat map: bits 0-2 (1 man-sized, > 1 large; the area it covers), bit 7 also counts as large |
| `$83` | `UBYTE[5]` | `saving_throw` | saving throws, 5 kinds (d20 + bonus >= value saves; SavingThrow) |
| `$88` | `UBYTE` | `movement_base` | base movement, copied into movement |
| `$89` | `UBYTE` | `highest_level` | highest level (hit dice) |
| `$8A` | `UBYTE` | `dual_class_level` | level of the former class when a human changed class: it works again once the new class goes beyond (FormerClassActive) |
| `$8B` | `UBYTE[8]` | `thief_skill` | thief skills: ECL character variables $53C-$543 (EclReadCharVar), as CoK +$E0 |
| `$93` | `UBYTE` | `control` | < $80 player character; bit 7: moved by the computer (NPC, monster), the low 7 bits its morale / 2 (CheckMorale); $B3 a charmed player character, $B2 a charmed NPC |
| `$94` | `UBYTE` | `unused_094` | the CoK NPC treasure share at this place (npc_share of the imported record); only copied from an imported character, never read |
| `$95` | `UBYTE` | `import_9d` | copied from offset $9D of an imported character; not used otherwise |
| `$96` | `UBYTE[7]` | `level_max` | highest level reached per class (before a level drain; raised with level) |
| `$9D` | `UBYTE[7]` | `level` | level per class (CL_*); sheet: Level |
| `$A4` | `UBYTE[7]` | `level_former` | levels of the former class of a dual-class human |
| `$AB` | `UBYTE[2]` | `attacks_base` | base attacks per 2 rounds, attacks 1 and 2 (ComputeAttacksThisRound halves them into attacks) |
| `$AD` | `UBYTE[2]` | `damage_dice_base` | base number of damage dice, attacks 1 and 2 |
| `$AF` | `UBYTE[2]` | `damage_sides_base` | base sides of the damage die, attacks 1 and 2 |
| `$B1` | `BYTE[2]` | `damage_bonus_base` | base damage bonus, attacks 1 and 2 |
| `$B3` | `UBYTE` | `armor_class_base` | encoded base armour class, copied into armor_class |
| `$B4` | `UBYTE` | `unused_0b4` | the CoK field str_bonus_applies at this place (of the imported record); only copied from an imported character, never read |
| `$B5` | `UBYTE` | `id` | monster number of an NPC (AddNpcToParty); for control >= $80 it names the combat pictures loaded with a game (LoadCombatSprites) |
| `$B6` | `UBYTE` | `hp_max_prev` | maximum hit points before a level drain |
| `$B7` | `UBYTE` | `weapon_mask` | usable weapons: sum of the class masks (DATA $71E7A) |
| `$B8` | `UBYTE` | `hp_base` | maximum hit points without the constitution bonus |
| `$B9` | `UBYTE` | `import_ed` | copied from offset $ED of an imported character; not used otherwise |
| `$BA` | `UBYTE` | `import_ee` | copied from offset $EE of an imported character; not used otherwise |
| `$BB` | `UBYTE` | `icon_head` | icon head part (0..$0D) |
| `$BC` | `UBYTE` | `icon_body` | icon body figure (0..31) |
| `$BD` | `UBYTE` | `icon_slot` | slot of the combat icon pictures: 0..7 party members (AddToParty), monsters from NextMonsterIconSlot; $0F while the icon is edited |
| `$BE` | `UBYTE` | `icon_size` | icon size (1 small, 2 large) |
| `$BF` | `UBYTE[6]` | `icon_colour` | icon colours, one byte per part: low nibble first shade, high nibble second (IconColourMap indexes) |
| `$C5` | `UBYTE` | `creature_flags` | creature type bits CREATURE_* (evil, mammal, ...), tested by effects and spells |
| `$C6` | `UBYTE` | `creature_flags2` | more creature type bits CREATURE2_* (person, immune to death magic, immune to poison, ...) |
| `$C7` | `UBYTE` | `item_count` | number of items owned (max 16) |
| `$C8` | `UBYTE` | `hands_used` | hands used by the readied items: sum of their ItemType.hands (RecalcStats) |
| `$C9` | `BYTE` | `save_bonus` | saving throw bonus: sum of Item.save_bonus of the readied items (RecalcStats) |
| `$CA` | `UBYTE` | `magic_resistance` | magic resistance in %: resists with d100 <= value + 5 x (11 - caster level) (CheckMagicResistance); the AI wastes no spell above 100 |
| `$CB` | `UBYTE` | `can_advance_level` | non zero: enough experience to train (CanAdvanceLevel); PrintPlayerName shows it in another colour |
| `$CC` | `UBYTE[141]` | `memorized` | memorized spells: spell id \| $80 = selected, still to be memorized |
| `$159` | `UBYTE[16]` | `known_spells` | spells known: bit (n-1) % 8 of byte (n-1) / 8 for spell n (DATA $721A8 bit table) |
| `$169` | `UBYTE[27]` | `spells_per_level` | spells that can be memorized: [class * 9 + level - 1] |
| `$184` | `UBYTE` | `active` | non zero: still in action (status okay or animated); cleared when the character falls or leaves the combat; only active members study spells |
| `$185` | `UBYTE` | `auto_control` | automatic control in combat (1 = AI); as CoK +$19A |
| `$186` | `UBYTE` | `thac0` | encoded current THAC0 (60 - THAC0; sheet: THAC0) |
| `$187` | `UBYTE` | `armor_class` | encoded current armour class (sheet: Armor Class) |
| `$188` | `UBYTE` | `armor_class_rear` | encoded AC from behind: armour, magic, ring and cloak parts - 2, no dexterity or shield (RecalcStats); attacks from behind use it |
| `$189` | `UBYTE[2]` | `attacks` | attacks left in this round, attacks 1 and 2: half of the rate per 2 rounds (HalfRound), one less per blow |
| `$18B` | `UBYTE[2]` | `damage_dice` | number of damage dice, attacks 1 and 2 (sheet: Damage %dd%s) |
| `$18D` | `UBYTE[2]` | `damage_sides` | sides of the damage die, attacks 1 and 2 |
| `$18F` | `BYTE[2]` | `damage_bonus` | damage bonus (signed), attacks 1 and 2: base, weapon, magic and strength (ApplyWeaponStats) |
| `$191` | `UBYTE` | `hp` | current hit points |
| `$192` | `UBYTE` | `movement` | current movement (sheet: Movement) |
| `$193` | `UBYTE` | `pad_193` | alignment byte at the end of the record |

## `GameVars` ($402 byte)

Game state block saved with the game ($400 bytes from GameVars + 1: GameVars points one byte before it, the ECL variables are 1-based). ECL variable N is GameVars + N; the variables $10 (party detects magic), $11/$23 (facing), $2D (square flags), $32 (wall ahead), $34/$35 (x, y) are computed by EclReadVar instead. Use by the scripts (tools/ecldis.py on ECL.GLB; "area N" below is block N of ECL.GLB, while current_area and NEW ECL use the game area number of block 0's table): $001-$03B engine variables, $097-$0C8 variables of the current area (cleared by EclStartArea; $0BF-$0C3 temporaries), $0C9-$2EE story state (flags set in one area and tested in a few others), $2EF-$34F string variables, $385 and $3E9 tables where area pairs keep their variables. LOAD PIECES writes a word, clearing the variable after its target. The test areas 1-3 can write any variable $001-$2EF by number.

| Offset | Tipo | Campo | Significato |
|---|---|---|---|
| `$00` | `UBYTE` | `ecl_var0` | base of the ECL variables: variable N is (&ecl_var0)[N] (EclReadVar/EclWriteVar); the byte before the saved block |
| `$01` | `BYTE` | `monster_hit_bonus` | to-hit bonus of the monsters (AttackRoll), signed; the scripts set it before some fights (10, 8, 6, 1, also -2 and -4 in area 34); EndCombat clears it |
| `$02` | `UBYTE` | `no_magic` | non zero: spells cannot be cast (CanUseMagicHere, combat menu, item menu, AI); set and cleared by the scripts of areas 24 and 47 |
| `$03` | `UBYTE` | `skip_next_step` | 255: DoMoveForward makes no step (on the overland map or in a dungeon, where it also resets it to 0); the scripts set it after moving the party; ExploreMenu and LOAD FILES reset it |
| `$04` | `UBYTE` | `shop_flag_unread` | set to 1 by the scripts before opening a shop or a shop dialogue; never read by the engine nor by the scripts |
| `$05` | `UBYTE` | `clock_fraction` | clock: tenths of a minute (carry at 10, TimeUnitSizes $71DD2); written by AdvanceTime |
| `$06` | `UBYTE` | `minutes` | clock: minutes, units (carry at 10); shown on the status line; area 5 adds 1 |
| `$07` | `UBYTE` | `minutes_tens` | clock: minutes, tens (carry at 6); shown on the status line |
| `$08` | `UBYTE` | `hours` | clock: hours (carry at 24); shown on the status line; from 14 on DrawSkyGround uses the evening sky; the scripts compare it with 14, area 4 sets 10 |
| `$09` | `UBYTE` | `days` | clock: days (carry at 30); area 47 adds 1 |
| `$0A` | `UBYTE` | `months` | clock: months (carry at 12) |
| `$0B` | `UBYTE` | `years` | clock: years, low byte (carry at 100: the count drops by 100 and the party members age one year, CarryTimeUnits) |
| `$0C` | `UBYTE` | `years_high` | clock: years, high byte; written only by SetGameTime (never called), AdvanceTime ignores it |
| `$0D` | `UBYTE` | `selected_character` | party member index of the scripts, never touched by the engine: area 42 loops it over the party (LOAD CHARACTER up to party_count); areas 28 and 40 read it without setting it |
| `$0E` | `UBYTE` | `area_entry_point` | entrance number (1..5) the scripts store before NEW ECL or a position change; read only by the test area 1 (PRINT): no other program and not the engine test it |
| `$0F` | `UBYTE` | `turn_undead_penalty` | subtracted from the cleric level (capped to 10 first) in TurnUndead, level 0 when bigger; the scripts set 6, 8, 9 or 20 in some areas and clear it on entering others |
| `$10` | `UBYTE` | `ecl_detects_magic` | ECL variable $10: computed by EclReadVar (1 if a member has EF_DETECTING_MAGIC); the byte itself is not read |
| `$11` | `UBYTE` | `ecl_facing` | ECL variable $11: facing, read from/written to PartyFacing by EclReadVar/EclWriteVar (in 4 steps in a dungeon) |
| `$12` | `UBYTE` | `game_speed` | game speed 0 (fastest)..9 (MAX_GAME_SPEED), 4 at start: message and animation delays (WaitGameSpeed, put_char, ShowCombatHit); GameSpeedMenu/CombatSpeedMenu; area 47 saves it, sets 5 and restores it, area 4 sets 9 |
| `$13` | `UBYTE` | `area_map_request` | map (GEO block) of the last LOAD FILES in a dungeon (EclLoadFiles, below $7F); LoadSavedGame loads it again with LoadAreaMap |
| `$14` | `UBYTE` | `building_is_temple` | 1: the building event (EclCombat without monsters) opens TempleMenu and then clears it; also hides selling and identifying in the item menu; set (and sometimes cleared) by the scripts at temples |
| `$15` | `UBYTE` | `monsters_removed` | monsters found inactive (killed or fled) when RemoveCombatMonsters takes the monsters off after a combat; area 42 compares it with 17 and 7 |
| `$16` | `UBYTE` | `current_area` | game area number (id in the table of ECL.GLB block 0, not the block index) of the program being run: AdventureLoop/EnterArea store EclArea after each start script, AdventureLoop loads that program on resuming; during a start script after NEW ECL it holds the previous program (EclNewEcl), which the scripts test to know where the party comes from; their own writes are overwritten |
| `$17` | `UBYTE` | `overland_prev_x` | column before the last step: overland_x before MoveOverland, or PartyX before DoMoveForward in a dungeon (AdventureLoop); the scripts copy it back into $34 to push the party back, and some set it |
| `$18` | `UBYTE` | `overland_prev_y` | row before the last step: overland_y before MoveOverland, or PartyY before DoMoveForward in a dungeon (AdventureLoop); the scripts copy it back into $35 to push the party back, and some set it |
| `$19` | `UBYTE` | `search_flags` | FLAG_SEARCH (bit 0): search mode, toggled by the explore menu, shown on the status line, a step takes ten minutes instead of one; FLAG_LOOKING (bit 1): the look command runs the after-step script in search mode (AdventureLoop); the scripts test bit 0 (== 1) |
| `$1A` | `UBYTE` | `hide_coords` | non zero: the status line does not show x,y and the area map command is refused (unless the cheat argument); writing non zero through ECL also leaves the area map view (EclWriteVar); set 0/1 by the scripts on entering areas |
| `$1B` | `UBYTE` | `monster_morale` | morale of the monsters of the encounter, set by the scripts (0..100, mostly 70..100): a monster flees when its morale value falls below 100 - monster_morale (CheckMorale) |
| `$1C` | `BYTE` | `party_movement_bonus` | signed, added to the movement of the party members in combat (ComputeMovement; minimum 1); set by areas 24 (-6) and 33; EndCombat clears it |
| `$1D` | `UBYTE` | `combat_nonlethal` | non zero: losing the fight does not end the game when someone is still up, and dying or dead members get up with 1 hp after the combat (CheckCombatOutcome, ShowCombatResults); never set by the scripts; EndCombat clears it |
| `$1E` | `UBYTE` | `no_monster_loot` | 1: the monsters' items are not added to the treasure after the combat (CollectMonsterLoot); set by the scripts of areas 26, 33, 39, 42, 49; EndCombat clears it |
| `$1F` | `UBYTE` | `no_combat_xp` | non zero: no experience after the combat (AwardExperience, ShowCombatResults); set and cleared by area 38; EndCombat clears it |
| `$20` | `UBYTE` | `party_count` | members in the party (max 8): AddToParty, RemoveCurrentMember, ReadSaveGame...; the scripts read it (RANDOM, loops, damage) |
| `$21` | `UBYTE` | `left_area` | 1: the last keypad step crossed the edge of the 16x16 area and the party was put on the edge (MoveForward); cleared by MoveForward and EnterArea; tested by the scripts to change area |
| `$22` | `UBYTE` | `dungeon_area` | 0: overland map, else dungeon (3D view; $11 reads the facing in 4 steps; dungeon combat backdrop, maps of LOAD FILES); 1 at start; writing it through ECL switches GameMode (EclWriteVar); set by the overland areas 1, 3, 6, 7, 14, 31, 50 |
| `$23` | `UBYTE` | `ecl_facing8` | ECL variable $23: PartyFacing in 8 steps (computed by EclReadVar; the byte is not read); the overland areas 6, 14, 31, 50 dispatch on it |
| `$24` | `UBYTE` | `full_frame` | 1 on the overland map: full picture frame (DrawPictureFrame) and the overland menu instead of the explore frame; set 0/1 by the overland areas |
| `$25` | `UBYTE` | `overland_x` | overland map: column (0..37), MoveOverland; the overland scripts read and set it |
| `$26` | `UBYTE` | `overland_y` | overland map: row (0..14), MoveOverland; the overland scripts read and set it |
| `$27` | `UBYTE` | `difficulty` | difficulty level 1..5 (DifficultyMenu; 3 at start): party to-hit bonus in AttackRoll, monster hp * (level + 1) / 4 in EclLoadMonster; areas 24/25 set 5, other scripts scale encounters with it |
| `$28` | `UBYTE` | `shop_price_mode` | price factor of the shop as one bit (ShopBuyMenu, ShopBuyItem): 1 value/16, 2 /8, 4 /4, 8 /2, 16 value, 32 x2, 64 x4, 128 x8, other values the value; the scripts set 16, 32 or 64 |
| `$29` | `UBYTE` | `div_remainder` | remainder of the last ECL DIVIDE (EclArithmetic) |
| `$2A` | `UBYTE` | `unused_02a` | not referenced by the engine nor by the scripts (static analysis: tools/ecldis.py and the decompiled code) |
| `$2B` | `UBYTE` | `rest_encounter_period` | rest steps between two encounter checks (0 = none), AskStopResting; with period 1 and chance 100 the camp menus hide Rest and Fix; set by the scripts, cleared by EclStartArea |
| `$2C` | `UBYTE` | `rest_encounter_chance` | chance in % of an encounter at each check while resting (AskStopResting); set by the scripts (some from tables), cleared by EclStartArea |
| `$2D` | `UBYTE` | `ecl_square_flags` | ECL variable $2D: flags of the party's square (computed, SquareFlagsHere) |
| `$2E` | `UBYTE` | `surprised_sides` | bit (combat_side + 1) set: that side is surprised, initiative -6 in the first round (PrepareCombatTurn); set by the scripts (0, 1, 2) before COMBAT; cleared by CombatMainLoop after the first round and by EndCombat |
| `$2F` | `BYTE` | `party_hit_bonus` | signed to-hit bonus of the party, adjusted by difficulty (AttackRoll); the scripts set 0 or negative values (-1..-11); EndCombat clears it |
| `$30` | `UBYTE` | `training_allowed` | non zero: the party menu offers training and class change; the training halls set 127 (area 10: 255); RollAbilityScores sets 255 while a new character trains; cleared when the party menu starts the game (LoadGameMenu) |
| `$31` | `UBYTE` | `building_is_vault` | 1: the building event (EclCombat without monsters) opens VaultMenu and clears it; set by the scripts of areas 1, 7, 13 |
| `$32` | `UBYTE` | `ecl_wall_ahead` | ECL variable $32: wall in front of the party (computed, WallAhead); area 42 writes 0 into the byte, which nothing reads |
| `$33` | `UBYTE` | `combat_river` | non zero: the wilderness combat map gets a river strip (PlaceWildStrip); set 0/1 by the overland areas 3, 6, 14, 31, 50 |
| `$34` | `UBYTE` | `ecl_party_x` | ECL variable $34: PartyX (read and written through EclReadVar/EclWriteVar) |
| `$35` | `UBYTE` | `ecl_party_y` | ECL variable $35: PartyY (read and written through EclReadVar/EclWriteVar) |
| `$36` | `UBYTE` | `attacked_friendly` | set by ConfirmAttack when the party attacks non hostile creatures, cleared by StartCombat; area 20 tests and clears it |
| `$37` | `UBYTE` | `encounter_distance` | squares between party and encounter: SETUP MONSTER sets the free steps ahead (at most encounter_distance_start), APPROACH decrements it, EclCombat caps it before the fight; SetupDeployGroups places the sides with it |
| `$38` | `UBYTE` | `encounter_distance_start` | starting distance of the encounter (operand of SETUP MONSTER); FreeStepsInDirection sets 2 on the overland map |
| `$39` | `UBYTE` | `print_colour` | colour of PRINT: non zero COLOUR_WHITE, 0 COLOUR_NORMAL (EclPrint); 11 at start; the scripts set 14 before a spoken line and 0 after |
| `$3A` | `UBYTE` | `area_style` | style of the area 0..4: frame (LoadFrame; 4 uses frame 0), big picture table AreaStyleBigPics $71FA3, sky (0 and 4 outdoors), combat backdrop; writing it through ECL reloads the frame (EclWriteVar) |
| `$3B` | `UBYTE` | `alt_day_sky` | non zero: in daytime outdoor areas the sky/ground picture uses frame 3 instead of 1 (DrawSkyGround); set by areas 4, 5, 42, 52, tested by 6, 12, 14; area 42 saves it in red_tower_saved_sky |
| `$3C` | `UBYTE[91]` | `unused_03c` | not referenced by the engine nor by the scripts (static analysis: tools/ecldis.py and the decompiled code) |
| `$97` | `UBYTE` | `area_var_97` | variable of the current area, with its own meaning in each area: cleared by EclStartArea (not when a saved game resumes); the area pairs that copy it into saved_area_vars keep it across NEW ECL |
| `$98` | `UBYTE` | `area_var_98` | variable of the current area, with its own meaning in each area: cleared by EclStartArea (not when a saved game resumes); the area pairs that copy it into saved_area_vars, saved_area_vars_short keep it across NEW ECL |
| `$99` | `UBYTE` | `area_var_99` | variable of the current area, with its own meaning in each area: cleared by EclStartArea (not when a saved game resumes); the area pairs that copy it into saved_area_vars, saved_area_vars_short keep it across NEW ECL |
| `$9A` | `UBYTE` | `area_var_9a` | variable of the current area, with its own meaning in each area: cleared by EclStartArea (not when a saved game resumes); the area pairs that copy it into saved_area_vars, saved_area_vars_short, the $2EF table of areas 24/25 keep it across NEW ECL |
| `$9B` | `UBYTE` | `area_var_9b` | variable of the current area, with its own meaning in each area: cleared by EclStartArea (not when a saved game resumes); the area pairs that copy it into saved_area_vars, saved_area_vars_short, the $2EF table of areas 24/25 keep it across NEW ECL |
| `$9C` | `UBYTE` | `area_var_9c` | variable of the current area, with its own meaning in each area: cleared by EclStartArea (not when a saved game resumes); the area pairs that copy it into saved_area_vars, saved_area_vars_short, the $2EF table of areas 24/25 keep it across NEW ECL |
| `$9D` | `UBYTE` | `area_var_9d` | variable of the current area, with its own meaning in each area: cleared by EclStartArea (not when a saved game resumes); the area pairs that copy it into saved_area_vars, saved_area_vars_short, the $2EF table of areas 24/25 keep it across NEW ECL |
| `$9E` | `UBYTE` | `area_var_9e` | variable of the current area, with its own meaning in each area: cleared by EclStartArea (not when a saved game resumes); the area pairs that copy it into saved_area_vars, saved_area_vars_short, the $2EF table of areas 24/25 keep it across NEW ECL |
| `$9F` | `UBYTE` | `area_var_9f` | variable of the current area, with its own meaning in each area: cleared by EclStartArea (not when a saved game resumes); the area pairs that copy it into saved_area_vars, saved_area_vars_short, the $2EF table of areas 24/25 keep it across NEW ECL |
| `$A0` | `UBYTE` | `area_var_a0` | variable of the current area, with its own meaning in each area: cleared by EclStartArea (not when a saved game resumes); the area pairs that copy it into saved_area_vars, saved_area_vars_short, the $2EF table of areas 24/25 keep it across NEW ECL |
| `$A1` | `UBYTE` | `area_var_a1` | variable of the current area, with its own meaning in each area: cleared by EclStartArea (not when a saved game resumes); the area pairs that copy it into saved_area_vars, saved_area_vars_short, the $2EF table of areas 24/25 keep it across NEW ECL |
| `$A2` | `UBYTE` | `area_var_a2` | variable of the current area, with its own meaning in each area: cleared by EclStartArea (not when a saved game resumes); the area pairs that copy it into saved_area_vars, saved_area_vars_short, the $2EF table of areas 24/25 keep it across NEW ECL |
| `$A3` | `UBYTE` | `area_var_a3` | variable of the current area, with its own meaning in each area: cleared by EclStartArea (not when a saved game resumes); the area pairs that copy it into saved_area_vars, saved_area_vars_short, the $2EF table of areas 24/25 keep it across NEW ECL |
| `$A4` | `UBYTE` | `area_var_a4` | variable of the current area, with its own meaning in each area: cleared by EclStartArea (not when a saved game resumes); the area pairs that copy it into saved_area_vars, saved_area_vars_short, the $2EF table of areas 24/25 keep it across NEW ECL; area 7 stores a text here (string variable $A4, through $B5) |
| `$A5` | `UBYTE` | `area_var_a5` | variable of the current area, with its own meaning in each area: cleared by EclStartArea (not when a saved game resumes); the area pairs that copy it into saved_area_vars, saved_area_vars_short, the $2EF table of areas 24/25 keep it across NEW ECL |
| `$A6` | `UBYTE` | `area_var_a6` | variable of the current area, with its own meaning in each area: cleared by EclStartArea (not when a saved game resumes); the area pairs that copy it into saved_area_vars, saved_area_vars_short, the $2EF table of areas 24/25 keep it across NEW ECL |
| `$A7` | `UBYTE` | `area_var_a7` | variable of the current area, with its own meaning in each area: cleared by EclStartArea (not when a saved game resumes); the area pairs that copy it into saved_area_vars, saved_area_vars_short, the $2EF table of areas 24/25 keep it across NEW ECL |
| `$A8` | `UBYTE` | `area_var_a8` | variable of the current area, with its own meaning in each area: cleared by EclStartArea (not when a saved game resumes); the area pairs that copy it into saved_area_vars keep it across NEW ECL |
| `$A9` | `UBYTE` | `area_var_a9` | variable of the current area, with its own meaning in each area: cleared by EclStartArea (not when a saved game resumes); the area pairs that copy it into saved_area_vars keep it across NEW ECL |
| `$AA` | `UBYTE` | `area_var_aa` | variable of the current area, with its own meaning in each area: cleared by EclStartArea (not when a saved game resumes); the area pairs that copy it into saved_area_vars keep it across NEW ECL |
| `$AB` | `UBYTE` | `area_var_ab` | variable of the current area, with its own meaning in each area: cleared by EclStartArea (not when a saved game resumes); the area pairs that copy it into saved_area_vars keep it across NEW ECL |
| `$AC` | `UBYTE` | `area_var_ac` | variable of the current area, with its own meaning in each area: cleared by EclStartArea (not when a saved game resumes); the area pairs that copy it into saved_area_vars keep it across NEW ECL |
| `$AD` | `UBYTE` | `area_var_ad` | variable of the current area, with its own meaning in each area: cleared by EclStartArea (not when a saved game resumes); the area pairs that copy it into saved_area_vars keep it across NEW ECL |
| `$AE` | `UBYTE` | `area_var_ae` | variable of the current area, with its own meaning in each area: cleared by EclStartArea (not when a saved game resumes); the area pairs that copy it into saved_area_vars keep it across NEW ECL |
| `$AF` | `UBYTE` | `area_var_af` | variable of the current area, with its own meaning in each area: cleared by EclStartArea (not when a saved game resumes); the area pairs that copy it into saved_area_vars keep it across NEW ECL |
| `$B0` | `UBYTE` | `area_var_b0` | variable of the current area, with its own meaning in each area: cleared by EclStartArea (not when a saved game resumes); the area pairs that copy it into saved_area_vars keep it across NEW ECL |
| `$B1` | `UBYTE` | `area_var_b1` | variable of the current area, with its own meaning in each area: cleared by EclStartArea (not when a saved game resumes); the area pairs that copy it into saved_area_vars keep it across NEW ECL |
| `$B2` | `UBYTE` | `area_var_b2` | variable of the current area, with its own meaning in each area: cleared by EclStartArea (not when a saved game resumes); the area pairs that copy it into saved_area_vars keep it across NEW ECL |
| `$B3` | `UBYTE` | `area_var_b3` | variable of the current area, with its own meaning in each area: cleared by EclStartArea (not when a saved game resumes); the area pairs that copy it into saved_area_vars keep it across NEW ECL |
| `$B4` | `UBYTE` | `area_var_b4` | variable of the current area, with its own meaning in each area: cleared by EclStartArea (not when a saved game resumes); the area pairs that copy it into saved_area_vars keep it across NEW ECL |
| `$B5` | `UBYTE` | `area_var_b5` | variable of the current area, with its own meaning in each area: cleared by EclStartArea (not when a saved game resumes); the area pairs that copy it into saved_area_vars keep it across NEW ECL; areas 21 and 39 use $B5..$C4 as a table indexed by the party y (21) or x (39) |
| `$B6` | `UBYTE` | `area_var_b6` | variable of the current area, with its own meaning in each area: cleared by EclStartArea (not when a saved game resumes); the area pairs that copy it into saved_area_vars keep it across NEW ECL |
| `$B7` | `UBYTE` | `area_var_b7` | variable of the current area, with its own meaning in each area: cleared by EclStartArea (not when a saved game resumes); the area pairs that copy it into saved_area_vars keep it across NEW ECL |
| `$B8` | `UBYTE` | `area_var_b8` | variable of the current area, with its own meaning in each area: cleared by EclStartArea (not when a saved game resumes); the area pairs that copy it into saved_area_vars keep it across NEW ECL |
| `$B9` | `UBYTE` | `area_var_b9` | variable of the current area, with its own meaning in each area: cleared by EclStartArea (not when a saved game resumes); the area pairs that copy it into saved_area_vars keep it across NEW ECL |
| `$BA` | `UBYTE` | `area_var_ba` | variable of the current area, with its own meaning in each area: cleared by EclStartArea (not when a saved game resumes); the area pairs that copy it into saved_area_vars keep it across NEW ECL |
| `$BB` | `UBYTE` | `area_var_bb` | variable of the current area, with its own meaning in each area: cleared by EclStartArea (not when a saved game resumes); the area pairs that copy it into saved_area_vars keep it across NEW ECL |
| `$BC` | `UBYTE` | `area_var_bc` | variable of the current area, with its own meaning in each area: cleared by EclStartArea (not when a saved game resumes); the area pairs that copy it into saved_area_vars keep it across NEW ECL |
| `$BD` | `UBYTE` | `area_var_bd` | variable of the current area, with its own meaning in each area: cleared by EclStartArea (not when a saved game resumes); the area pairs that copy it into saved_area_vars keep it across NEW ECL |
| `$BE` | `UBYTE` | `area_var_be` | variable of the current area, with its own meaning in each area: cleared by EclStartArea (not when a saved game resumes); the area pairs that copy it into saved_area_vars keep it across NEW ECL |
| `$BF` | `UBYTE` | `script_temp0` | temporary of the scripts (all areas): menu choices, results of GETTABLE/AND/COMPARE; areas 1-3 also use it as a word with script_temp1 |
| `$C0` | `UBYTE` | `script_temp1` | temporary of the scripts; high byte of the word script_temp0 in areas 1-3; area 33 prints the bytes from here as a string |
| `$C1` | `UBYTE` | `script_temp2` | temporary of the scripts; areas 1-3 use it as a word (with script_temp3) to index any variable |
| `$C2` | `UBYTE` | `script_temp3` | temporary of the scripts; high byte of the word script_temp2 in areas 1-3 |
| `$C3` | `UBYTE` | `script_temp4` | temporary of the scripts |
| `$C4` | `UBYTE` | `area_var_c4` | variable of the current area, with its own meaning in each area: cleared by EclStartArea (not when a saved game resumes); the area pairs that copy it into saved_area_vars keep it across NEW ECL |
| `$C5` | `UBYTE` | `area_var_c5` | variable of the current area, with its own meaning in each area: cleared by EclStartArea (not when a saved game resumes); the area pairs that copy it into saved_area_vars keep it across NEW ECL |
| `$C6` | `UBYTE` | `area_map` | map id stored by LoadAreaMap (never read by the engine); in the range of the area variables: cleared by EclStartArea and used as an ordinary variable by the scripts of 12 areas (6, 8, 14, 19, 21, 29, 30, 31, 33, 34, 47, 50), so a LOAD FILES overwrites their value |
| `$C7` | `UBYTE` | `area_var_c7` | variable of the current area, with its own meaning in each area: cleared by EclStartArea (not when a saved game resumes); the area pairs that copy it into saved_area_vars keep it across NEW ECL |
| `$C8` | `UBYTE` | `area_var_c8` | variable of the current area, with its own meaning in each area: cleared by EclStartArea (not when a saved game resumes); the area pairs that copy it into saved_area_vars keep it across NEW ECL |
| `$C9` | `UBYTE` | `phlan_places_seen` | bit flags of the Phlan places already visited (first-visit scenes): bits 2, 4, 16, 64 in area 5, bits 1, 8, 32, 128 in area 12 (8 also in area 13); area 13 sets 119 |
| `$CA` | `UBYTE` | `phlan_scene_flags` | areas 5 and 12: bits of town scenes already shown (bit 1 docks, bit 2 children) |
| `$CB` | `UBYTE` | `phlan_story_bits` | bit flags in areas 12/13: seer's darkness prophecy, Rolf meeting at the dock, ship captain's proposal |
| `$CC` | `UBYTE` | `phlan_late_places_seen` | area 13 first-visit bits for Phlan sites (park, lake, inn, library, Elminster's appearance) |
| `$CD` | `UBYTE` | `unused_0cd` | not referenced by the engine nor by the scripts (static analysis: tools/ecldis.py and the decompiled code) |
| `$CE` | `UBYTE` | `council_meeting_bits` | bits for the Phlan council audiences (Sasha, Unhar, Shal) in areas 5/12/13; area 13 clears it when the party is back in Phlan |
| `$CF` | `UBYTE` | `phlan_gate_just_entered` | set to 1 when the party enters Phlan through a gate, cleared on the next gate step so the leave prompt is skipped (areas 5/13) |
| `$D0` | `UBYTE` | `came_to_phlan_from_area24` | area 13 sets it to 1 when it is entered from area 24 (block 24 of ECL.GLB, whose game area id is 39: current_area = 39); non zero skips Rolf's dock meeting |
| `$D1` | `UBYTE` | `bar_ettin_challenger_met` | area 12: set after the bar patron's first greeting, before he offers the ettin fight |
| `$D2` | `UBYTE` | `council_missions_offered` | bits in area 12 for the missions the clerk has offered (Priam, Vala, Cormyr, Sasha); area 5 uses bits for the gate warrior and the hostage family |
| `$D3` | `UBYTE` | `phlan_siege_state` | area 5: 1 after the dragon attack at the gate, 255 once the hostage family is rescued; tested by the council in area 12 |
| `$D4` | `UBYTE` | `library_search_count` | area 12 town library: counts the searches and picks the find (ON GOTO) |
| `$D5` | `UBYTE` | `seer_prophecies_seen` | area 12 bits for each prophecy the seer has told; bit 128 set in area 5 for the soldier's report |
| `$D6` | `UBYTE` | `council_mission` | council mission accepted in area 12 (its number; 255 while offered): 1 done in area 34, 2 in area 22, 3 in area 38, 4 in area 11, which set 128; area 12 clears it when the mission is rewarded |
| `$D7` | `UBYTE` | `phlan_return_init_done` | area 13 sets it to 255 the first time the party is placed back on a Phlan street |
| `$D8` | `UBYTE` | `overland_zone` | area 6/14 overland: zone code from the map lookup, dispatched with ON GOTO |
| `$D9` | `UBYTE` | `overland_step_count` | area 6/14: step counter that triggers an overland event every 6/10 steps then resets |
| `$DA` | `UBYTE` | `overland_site` | area 6/9: index of the overland site entered (table lookup of position and facing) |
| `$DB` | `UBYTE` | `overland_sites_cleared` | area 6 masks site events with these bits; area 9 sets bit 128 when the giants' hoard is taken |
| `$DC` | `UBYTE` | `unused_0dc` | not referenced by the engine nor by the scripts (static analysis: tools/ecldis.py and the decompiled code) |
| `$DD` | `UBYTE` | `overland_sights_seen` | area 6 bits: dragon cave entrance revealed, crater of Phlan temple scene seen |
| `$DE` | `UBYTE[2]` | `unused_0de` | not referenced by the engine nor by the scripts (static analysis: tools/ecldis.py and the decompiled code) |
| `$E0` | `UBYTE` | `melvaunt_crater_seen` | area 6: set to 1 at the crater of Melvaunt temple, tested at the crater of Phlan |
| `$E1` | `UBYTE` | `overland_camp_loot_given` | area 6: first visit gives fixed items then sets 1; later visits give random treasure |
| `$E2` | `UBYTE` | `left_arcam_labyrinth` | set to 1 by area 21 when the party goes up to the surface; area 6 tests and clears it |
| `$E3` | `UBYTE[4]` | `unused_0e3` | not referenced by the engine nor by the scripts (static analysis: tools/ecldis.py and the decompiled code) |
| `$E7` | `UBYTE` | `limbo_from_area` | area 7 saves current_area on arrival at Elminster's camp and branches on where the party came from |
| `$E8` | `UBYTE` | `elminster_trophies_shown` | area 7 bits for items shown to Elminster (dracolich, drow ring, Marcus' tower, orbs) |
| `$E9` | `UBYTE` | `elminster_story_bits` | area 7 bits for each part of the story told to Elminster |
| `$EA` | `UBYTE` | `elminster_gift_given` | area 7: set to 1 after Elminster hands over his saved magic |
| `$EB` | `UBYTE` | `elminster_briefings` | area 7 bits for Elminster's briefings (Kalistes' lands, glabrezu Tanetal, limbo winds) |
| `$EC` | `UBYTE` | `area7_event_bits` | area 7: bits of the events already seen, tested with the mask in area_var_a1 |
| `$ED` | `UBYTE[10]` | `unused_0ed` | not referenced by the engine nor by the scripts (static analysis: tools/ecldis.py and the decompiled code) |
| `$F7` | `UBYTE` | `zhentil_keep_entry` | area 8: 1 after entering Zhentil Keep, 2 after passing into Manshoon's tower; area 28 tests 2 and sets it back to 1 |
| `$F8` | `UBYTE` | `city_places_seen` | first-visit bits for shops/bars/arena in Zhentil Keep (area 8) and Mulmaster (area 15) |
| `$F9` | `UBYTE` | `zk_alarm_stage` | area 8: incremented each time guards answer the alarm, ON GOTO picks the next response |
| `$FA` | `UBYTE` | `zk_events` | bits in area 8 (1 gate guard fight, 4 wounded man, 2 wagon sneak) and bits 64/128 in area 15; the area 8 tavern ANDs it with 8 into itself, clearing it (a script slip: bit 8 is never set) |
| `$FB` | `UBYTE` | `zk_drow_barracks_fights` | area 8: counts fights in the drow barracks (empty after 8) |
| `$FC` | `UBYTE` | `mulmaster_barracks_state` | area 15 counts barracks fights (empty after 8); area 14 shows Mulmaster sealed when it is 255, which no script sets |
| `$FD` | `UBYTE` | `mulmaster_lairs_cleared` | area 15 bits for overrun Mulmaster sites cleared (banshees, purple worms, salamanders, margoyles, spiders) |
| `$FE` | `UBYTE[7]` | `unused_0fe` | not referenced by the engine nor by the scripts (static analysis: tools/ecldis.py and the decompiled code) |
| `$105` | `UBYTE` | `outpost_events_a` | area 9 bit flags for village/keep events (wounded man, priests' bodies, huntsman) |
| `$106` | `UBYTE` | `outpost_events_b` | area 9 bit flags (abandoned farmhouse, coughing man, keep knights, giants' hoard) |
| `$107` | `UBYTE` | `hidden_weapons_known` | area 9: set to 1 when told where the weapons are hidden, tested at the stores |
| `$108` | `UBYTE` | `ransacked_store_searched` | area 9: set to 1 after searching the ransacked supply store |
| `$109` | `UBYTE` | `outpost_events_c` | area 9 bit flags (basilisk village fight, innkeeper, tired warrior) |
| `$10A` | `UBYTE[10]` | `unused_10a` | not referenced by the engine nor by the scripts (static analysis: tools/ecldis.py and the decompiled code) |
| `$114` | `UBYTE` | `steading_events_a` | area 10 giant steading bit flags (courtyard battle, Kardal, cloud giants' table) |
| `$115` | `UBYTE` | `steading_events_b` | area 10 bit flags (gate opened by hill giants, assassins, fire knife commander); area 17 tests bit 64 |
| `$116` | `UBYTE` | `shaman_vault_opened` | area 10: set to 255 on finding the shamans' vault, tested by the doors in areas 9/10 |
| `$117` | `UBYTE` | `steading_rumor_index` | area 10: counter cycling the overheard tavern rumors |
| `$118` | `UBYTE` | `steading_rooms_cleared` | area 10: one bit per private guard room fought |
| `$119` | `UBYTE` | `steading_squares_fought` | area 10: bits (by square code) of wandering fights already done |
| `$11A` | `UBYTE` | `steading_events_c` | area 10 bit flags (pickpocket, money found, authority challenge) |
| `$11B` | `UBYTE` | `steading_warning_count` | area 10: counts the giants' warnings to leave; set to 4 to stop them |
| `$11C` | `UBYTE[7]` | `unused_11c` | not referenced by the engine nor by the scripts (static analysis: tools/ecldis.py and the decompiled code) |
| `$123` | `UBYTE` | `kimarr_defeated` | set to 1 in area 11 when Kimarr (blue dragon) dies; tested in areas 6, 11 and 12 |
| `$124` | `UBYTE` | `taydome_events_a` | area 11 Taydome's keep bit flags (giants' greeting, tapestries, library) |
| `$125` | `UBYTE` | `taydome_events_b` | area 11 bit flags (feasting giants, training hall, barracks, Ruoln's talk) |
| `$126` | `UBYTE` | `taydome_events_c` | area 11 bit flags (Kimarr's intrusion scene, cupboard, parchment) |
| `$127` | `UBYTE` | `ruoln_state` | area 11: 1 while Ruoln guides the party, 2 after slipping away / Kimarr's defeat |
| `$128` | `UBYTE` | `taydome_guard_freed` | area 11: set to 1 when the chained guard is freed; he joins a later fight |
| `$129` | `UBYTE` | `taydome_notes_bits` | area 11 bit flags for the fading notes and dead guard scenes |
| `$12A` | `UBYTE` | `taydome_wander_count` | area 11: counts wandering encounters before Kimarr's defeat |
| `$12B` | `UBYTE` | `unused_12b` | not referenced by the engine nor by the scripts (static analysis: tools/ecldis.py and the decompiled code) |
| `$12C` | `UBYTE` | `taydome_note_index` | area 11: index of the next scribbled note found (ON GOSUB, up to 8) |
| `$12D` | `UBYTE` | `followed_quil` | area 11: set to 1 when the party follows Quil |
| `$12E` | `UBYTE[4]` | `unused_12e` | not referenced by the engine nor by the scripts (static analysis: tools/ecldis.py and the decompiled code) |
| `$132` | `UBYTE` | `dragon_cave_events_a` | area 17 bit flags (tunnel cave-in, ring thrown, magic breeze, fire giant mage) |
| `$133` | `UBYTE` | `dragon_cave_events_b` | area 17 bit flags (warning the dragons, assassins' table) |
| `$134` | `UBYTE` | `assassin_guide_bits` | area 17 bits for the assassin escort; bit 1 also tested in area 6 |
| `$135` | `UBYTE` | `hill_giant_plan_state` | area 17: 1/2 after talking to the hill giants about the fire giant mage, 3 once their cave-in is sprung |
| `$136` | `UBYTE[11]` | `unused_136` | not referenced by the engine nor by the scripts (static analysis: tools/ecldis.py and the decompiled code) |
| `$141` | `UBYTE` | `modthryth_defeated` | area 18: set to 255 after the fight with Modthryth's dracoliches, changes the aerie events |
| `$142` | `UBYTE` | `aerie_events_a` | area 18 dragon aerie bit flags (first battle, scroll, Modthryth's spell) |
| `$143` | `UBYTE` | `aerie_wander_count` | area 18: counts wandering encounters, ON GOTO picks the next |
| `$144` | `UBYTE` | `aerie_keys_found` | area 18 bits for the four keys (silver, blue steel, large, copper); 255 opens the four locks |
| `$145` | `UBYTE` | `aerie_events_b` | area 18 bit flags for the Modthryth pursuit scenes |
| `$146` | `UBYTE` | `aerie_events_c` | area 18 bit flags (dragons' quarrel, homage, amphora) |
| `$147` | `UBYTE[9]` | `unused_147` | not referenced, except $14A: area 11 writes a character byte there (SAVE TABLE with base $AB and index 159, a script slip), which nothing reads |
| `$150` | `UBYTE` | `thorne_lair_events_a` | area 19 bit flags (arrival, captives, tremor, horn of doom) |
| `$151` | `UBYTE` | `thorne_lair_doors` | area 19 bits for the secret doors / Raizel's pit trap |
| `$152` | `UBYTE` | `thorne_defeated` | set to 255 in area 19 after Thorne is beaten; tested in areas 6, 7, 12, 19, 23, 27, 29, 36 |
| `$153` | `UBYTE` | `raizel_guide_bits` | area 19 bits for Raizel's guidance scenes |
| `$154` | `UBYTE` | `thorne_lair_events_b` | area 19 bit flags (Raizel's loot, dragons' hall, ki-rin spirit) |
| `$155` | `UBYTE` | `raizel_left_with_prisoners` | area 19: set to 255 when Raizel leaves with the freed prisoners |
| `$156` | `UBYTE` | `thorne_lair_events_c` | area 19 bit flags (rotting corpse, old man's gift) |
| `$157` | `UBYTE[8]` | `unused_157` | not referenced by the engine nor by the scripts (static analysis: tools/ecldis.py and the decompiled code) |
| `$15F` | `UBYTE` | `patrol_encounter_chance` | areas 20/28: random patrol chance, raised by 10/5 each time no patrol shows |
| `$160` | `UBYTE` | `zk_dungeon_flags` | Zhentil Keep dungeon bit flags (examination room, escorts): area 28 sets and clears bits (255 at once), area 29 bits 1, 2 and clears 1 and 8 |
| `$161` | `UBYTE` | `gelt_released` | set to 1 when the gelt is destroyed (area 28) or freed (area 29); area 28 skips its scene |
| `$162` | `UBYTE` | `manshoon_defeated` | set to 255 in area 29 when Manshoon flees; tested in areas 20, 27, 28 |
| `$163` | `UBYTE` | `zk_dungeon_events` | area 28 bit flags (fanatics, spiders, guards' stand, dragon allies) |
| `$164` | `UBYTE` | `manshoon_chamber_events` | area 28 bits in Manshoon's lower chamber (necklace, roof collapse) |
| `$165` | `UBYTE` | `zk_patrols_cleared` | area 28: bit per patrol type beaten; 255 stops the patrols |
| `$166` | `UBYTE` | `zk_visit_count` | area 8 counts entries into Zhentil Keep (to 3); the clerics' quiz in area 29 checks it |
| `$167` | `UBYTE` | `zk_alarm_guard_count` | area 28: number of guards sent after the alarm at the gate (0, 5, 6, 12; 255 when done); area 29 sets 1 |
| `$168` | `UBYTE` | `zk_shaft_x` | area 28: x of the wagon shaft where forces gathered |
| `$169` | `UBYTE` | `zk_shaft_y` | area 28: y of the wagon shaft where forces gathered |
| `$16A` | `UBYTE` | `zk_shaft_visits` | area 28: counts visits to the wagon shaft, used as random range |
| `$16B` | `UBYTE` | `zk_patrol_index` | area 28: patrol table index, wraps after 3 |
| `$16C` | `UBYTE` | `conjurer_alerted` | area 28: the conjuring master has been disturbed (set 1, cleared); area 29 sets it |
| `$16D` | `UBYTE` | `red_tower_saved_sky` | area 42: copy of alt_day_sky, saved on entering and restored on changing level |
| `$16E` | `UBYTE` | `myth_drannor_sights_seen` | area 6 bits: Myth Drannor ruins scene and Red Tower ambush seen |
| `$16F` | `UBYTE` | `red_tower_counter_a` | area 42: counter raised by one event, compared with 4 |
| `$170` | `UBYTE` | `red_tower_encounter_chance` | area 42: random encounter chance, starts at 20 and grows by 10 |
| `$171` | `UBYTE` | `red_tower_alert_limit` | area 42: alert level at which reinforcements arrive (compared with red_tower_alert) |
| `$172` | `UBYTE` | `red_tower_events_a` | area 42 bit flags (garden arrival, guard line, 14 warriors) |
| `$173` | `UBYTE` | `red_tower_events_b` | area 42 bit flags (killer trees, brutes, cultists, dead hero) |
| `$174` | `UBYTE` | `red_tower_counter_b` | area 42: counter raised by the otyugh escape event, compared with 4 |
| `$175` | `UBYTE` | `hand_mosaic_visits` | area 48: counts visits to the palm of the hand mosaic |
| `$176` | `UBYTE` | `red_tower_guard_line_y` | area 42: y of the square where the guards formed their line |
| `$177` | `UBYTE` | `red_tower_sanctum_state` | area 42: 1 after the enthralling scene, 2 after opening the coffins |
| `$178` | `UBYTE` | `red_tower_alert` | area 42: alarm level of the tower garrison (bits 1/2, then 7, 15, 31, 255); area 48 tests 7 |
| `$179` | `UBYTE` | `red_tower_wizards_fought` | area 42: set to 1 once the wizard battle has happened |
| `$17A` | `UBYTE` | `red_tower_level` | area 42: current tower level (sets position from tables, printed on arrival) |
| `$17B` | `UBYTE[2]` | `unused_17b` | not referenced by the engine nor by the scripts (static analysis: tools/ecldis.py and the decompiled code) |
| `$17D` | `UBYTE` | `tyr_temple_events_a` | area 30 Temple of Tyr bit flags (meeting room, altar stain, braziers lit); area 34 sets bit 1 |
| `$17E` | `UBYTE` | `tyr_temple_events_b` | areas 30/34 bit flags (warded paint, vampire's office, bells) |
| `$17F` | `UBYTE` | `tyr_temple_events_c` | areas 30/34 bit flags (Tyr's blessing, ritual at the altar) |
| `$180` | `UBYTE` | `tyr_temple_events_d` | area 30 bit flags (Priam's fate, vampire's arrows page); area 34 uses bit 8 |
| `$181` | `UBYTE` | `tyr_temple_cleansed` | set to 1 in area 30 when the braziers and bells are restored; tested in areas 6, 8, 12, 30, 34 |
| `$182` | `UBYTE` | `priam_char_index` | areas 30/34: party slot of Priam from LOAD PIECES 'PRIAM' ($80 added when he is not standing, 255 if absent); LOAD PIECES writes a word, clearing returning_from_crypt |
| `$183` | `UBYTE` | `returning_from_crypt` | area 34 sets 1 on its up-stairs so area 30 places the party there; area 30 clears it, and so does every LOAD PIECES into priam_char_index (word write) |
| `$184` | `UBYTE` | `tyr_library_searched` | area 30: set to 1 after the ruined library is searched |
| `$185` | `UBYTE` | `tyr_judgment_felt` | area 34: set to 1 after the presence judges the party |
| `$186` | `UBYTE` | `tyr_bells_rung` | area 30: counts how many times the bells were rung |
| `$187` | `UBYTE` | `unused_187` | not referenced by the engine nor by the scripts (static analysis: tools/ecldis.py and the decompiled code) |
| `$188` | `UBYTE` | `tyr_brazier_index` | area 30: next brazier to light (ON GOSUB) |
| `$189` | `UBYTE` | `unused_189` | not referenced by the engine nor by the scripts (static analysis: tools/ecldis.py and the decompiled code) |
| `$18A` | `UBYTE` | `priam_armory_found` | set to 1 in area 34 when the armory is found; tested by the mission list in area 12 |
| `$18B` | `UBYTE` | `unused_18b` | not referenced by the engine nor by the scripts (static analysis: tools/ecldis.py and the decompiled code) |
| `$18C` | `UBYTE` | `drow_caves_events_a` | area 20 bit flags (coach, sharp-eyed drow, ladder ambush); area 26 sets bit 1 |
| `$18D` | `UBYTE` | `drow_patrols_cleared` | area 20: bit per patrol type beaten; 255 stops the patrols |
| `$18E` | `UBYTE` | `patrol_table_index` | areas 20/28: random patrol type index used for table lookups |
| `$18F` | `UBYTE` | `traned_status` | Traned's status (STATUS_*): areas 20, 26, 28 copy it from his ECL variable $5EE (slot traned_char_index); the scripts also set 6 (dead: not with the party), 1 (area 26) and 5 (area 41, when he leaves); tested above 1 and against 0 |
| `$190` | `UBYTE` | `came_by_wagon` | area 20 sets it when the party takes the supply wagons; area 28 tests it, area 8 tests and clears it |
| `$191` | `UBYTE` | `drow_coach_events` | areas 20/26 bits for the coach ride and its ambush |
| `$192` | `UBYTE` | `drow_ambushes_done` | area 20: bits of drow archer ambushes done, 15 = all |
| `$193` | `UBYTE` | `traned_ambush_count` | area 20: counts the halfling's ambushes before Traned offers to join |
| `$194` | `UBYTE` | `ladder_pulled_y` | area 20: row where the ladder was drawn up; 0 once put back |
| `$195` | `UBYTE` | `drow_caves_events_b` | area 20 bit flags (drow king pillar, Zhentilar meeting, umber hulks) |
| `$196` | `UBYTE` | `drow_caves_events_c` | area 20 bit flags (door burst, meeting Traned, captives) |
| `$197` | `UBYTE` | `traned_char_index` | areas 20/26/28: party slot of Traned from LOAD PIECES 'TRANED' ($80 added when he is not standing, 255 if absent; the low 3 bits select him); LOAD PIECES writes a word, clearing coach_wrecked |
| `$198` | `UBYTE` | `coach_wrecked` | set to 1 in areas 20/26 when the coach crashes or bolts; every LOAD PIECES into traned_char_index (areas 20/26/28) clears it (word write) |
| `$199` | `UBYTE[2]` | `unused_199` | not referenced by the engine nor by the scripts (static analysis: tools/ecldis.py and the decompiled code) |
| `$19B` | `UBYTE` | `arcam_caves_events` | area 21 bit flags (Arcam flees, prisoner escape, envoy, bag); area 23 uses bit 128 |
| `$19C` | `UBYTE` | `arcam_tunnel_exit_known` | set to 255 by area 21 on going up; area 6 then shows the tunnel underground |
| `$19D` | `UBYTE` | `arcam_stairs_exit_known` | set to 255 by area 21 on going up; area 6 then shows the stairs into the earth |
| `$19E` | `UBYTE` | `council_missions_done` | bits of the finished council missions: 1 area 11, 2 area 30, 4 area 22, 8 area 38, 16 area 43 (31 = all); listed in area 27, compared with council_missions_seen in area 21 |
| `$19F` | `UBYTE` | `arcam_alert_state` | area 21: 0/1/2 state of Arcam's guards, copied to surprised_sides |
| `$1A0` | `UBYTE` | `council_missions_seen` | area 21: value of council_missions_done at the last visit (64 at first) |
| `$1A1` | `UBYTE` | `arcam_encounter_chance` | area 21: wandering encounter chance, starts at 25 and grows by 10 |
| `$1A2` | `UBYTE` | `wilderness_terrain` | terrain kind of the wilderness combat map (GenerateWildernessMap -> CombatTerrainKind); area 23 sets 0 or 1 |
| `$1A3` | `UBYTE` | `arcam_merc_teams` | area 21: number of Arcam's mercenary teams left; area 27 prints it |
| `$1A4` | `UBYTE` | `arcam_caves_flags` | area 21 bit flags (skulking beholder, chant); 255 ends the wandering events |
| `$1A5` | `UBYTE` | `arcam_cell_flags` | area 21: bits of the prison cells already visited; area 23 uses bits 64/128 |
| `$1A6` | `UBYTE` | `arcam_squads_cleared` | area 21: bit per encounter group beaten; 255 stops them |
| `$1A7` | `UBYTE` | `arcam_chancellor_state` | area 21: 1 after Arcam's mercenaries muster, 2 when the chancellor covers his retreat |
| `$1A8` | `UBYTE` | `arcam_contract_state` | 1 when the party accepts the job in area 27; 2 after Thorne (19), Manshoon (29) or area 49 victory; area 21 resets |
| `$1A9` | `UBYTE` | `fled_arcam_caves` | set to 1 when the party flees area 21; area 27 then mocks the failed heroes |
| `$1AA` | `UBYTE` | `vala_state` | area 22: Vala's state (1 disappointed / left, 255 gave the shield); area 12 mission list tests it |
| `$1AB` | `UBYTE` | `vaasa_cave_flags` | area 22 flags (bit 128 Vala's body, 255 end) also tested in area 12 |
| `$1AC` | `UBYTE` | `vaasa_cave_events_a` | area 22 bit flags (silver lady, giants' talk, breaking through) |
| `$1AD` | `UBYTE` | `vaasa_cave_events_b` | area 22 bit flags (worldstone, gnarled staff, crucible); 15 = done |
| `$1AE` | `UBYTE` | `vaasa_cave_events_c` | area 22 bit flags (rock taken, Vala's charge, tyrant's flame) |
| `$1AF` | `UBYTE` | `vaasa_cave_events_d` | area 22 bit flags (hill giants, rock monsters, Vaasan breach) |
| `$1B0` | `UBYTE[9]` | `unused_1b0` | not referenced by the engine nor by the scripts (static analysis: tools/ecldis.py and the decompiled code) |
| `$1B9` | `UBYTE` | `gothmenes_phlan_events_a` | area 36 bit flags (Sasha pulled through the door, horn of doom, monument, park) |
| `$1BA` | `UBYTE` | `gothmenes_phlan_events_b` | area 36 bit flags (mausoleum guards, plaza screams, gown, Cadorna) |
| `$1BB` | `UBYTE` | `iron_wall_opened` | area 36: set to 255 when the horn's final note breaks the iron wall |
| `$1BC` | `UBYTE` | `sasha_events` | area 36 bits for Sasha's scenes; area 12 tests whether she has returned |
| `$1BD` | `UBYTE` | `cadorna_wedding_stopped` | area 36: set to 255 once the wedding ceremony is broken up |
| `$1BE` | `UBYTE[10]` | `unused_1be` | not referenced by the engine nor by the scripts (static analysis: tools/ecldis.py and the decompiled code) |
| `$1C8` | `UBYTE` | `doom_clock_tick` | areas 45/46: state of the clock that strikes while the party fights (0, 1, 2) |
| `$1C9` | `UBYTE` | `gothmenes_shelves_seen` | area 46: bit per library shelf examined |
| `$1CA` | `UBYTE` | `gothmenes_books_burned` | area 46: bits for Gothmenes' favorite book collections |
| `$1CB` | `UBYTE` | `gothmenes_displays_seen` | area 45: bit per treasure display examined |
| `$1CC` | `UBYTE` | `gothmenes_exhibits_seen` | area 45: bits for the museum exhibits (torture tools, stuffed beings, hoard) |
| `$1CD` | `UBYTE` | `doom_clock_limit` | area 37 sets it (66 or 77): number of clock strikes before the end; areas 45/46 compare doom_clock_strikes with it |
| `$1CE` | `UBYTE` | `doom_clock_strikes` | areas 45/46: counts the clock strikes (printed), compared with doom_clock_limit |
| `$1CF` | `UBYTE` | `bane_crystal_taken` | area 45: 255 when a hero grabs the Crystal of Bane, 0 when it drops; tested in areas 37 and 46 |
| `$1D0` | `UBYTE` | `final_area_resumed` | 255: the final area is entered again and its introduction is skipped (set by areas 45/46, tested by 37 and 47) |
| `$1D1` | `UBYTE` | `elminster_join_choice` | area 37 menu choice when Elminster offers to come along; tested in area 46 |
| `$1D2` | `UBYTE` | `gothmenes_palace_events_a` | bit flags of areas 37 (footsteps, Xoham, dragon circle) and 45 (bits 32/128); area 46 tests bits 32/64 |
| `$1D3` | `UBYTE` | `gothmenes_palace_events_b` | areas 37/45/46 bit flags (dragons' terror, secret door, clerics' box) |
| `$1D4` | `UBYTE` | `gothmenes_palace_events_c` | areas 37/45/46 bit flags (horn voices, minions dismayed, crystal) |
| `$1D5` | `UBYTE` | `gothmenes_palace_events_d` | area 46 bit flags (horn voices, Xoham's orders, dragons, minions) |
| `$1D6` | `UBYTE` | `gothmenes_palace_events_e` | area 46 bit flags (dragons, minions charge, ambush, chambers) |
| `$1D7` | `UBYTE` | `myth_drannor_events_a` | area 38 bit flags (knights scouting, rope over wall, elf at table, spectres) |
| `$1D8` | `UBYTE` | `tyranthraxus_defeated` | set to 255 in area 38 after the fight with Tyranthraxus; tested in areas 12 and 38 |
| `$1D9` | `UBYTE` | `myth_drannor_events_b` | area 38 bit flags (knights, rakshasa illusion) |
| `$1DA` | `UBYTE` | `md_stuck_door_opened` | area 38: set to 1 once the stuck door opens |
| `$1DB` | `UBYTE` | `nacacia_events` | area 38 bits for Nacacia's scenes |
| `$1DC` | `UBYTE[10]` | `unused_1dc` | not referenced by the engine nor by the scripts (static analysis: tools/ecldis.py and the decompiled code) |
| `$1E6` | `UBYTE` | `kalistes_land_zone` | area 50: zone code from the map lookup, like overland_zone |
| `$1E7` | `UBYTE` | `kalistes_land_steps` | area 50: step counter (event every 4 steps) |
| `$1E8` | `UBYTE` | `kalistes_land_site` | area 50 site index (ON GOSUB); area 53 uses it to pick the arrival point |
| `$1E9` | `UBYTE` | `area50_mask` | area 50: mask read in an AND, never written (always 0) |
| `$1EA` | `UBYTE` | `kalistes_land_loot_given` | area 50: first visit gives fixed treasure then sets 1; later random treasure |
| `$1EB` | `UBYTE` | `spider_realm_score_0` | area 53: one of seven event counters (raised as events happen there, set to 6 once above 5) |
| `$1EC` | `UBYTE` | `spider_realm_score_1` | area 53: one of seven event counters (raised as events happen there, set to 6 once above 5) |
| `$1ED` | `UBYTE` | `spider_realm_score_2` | area 53: one of seven event counters (raised as events happen there, set to 6 once above 5); area 55 adds 2 |
| `$1EE` | `UBYTE` | `spider_realm_score_3` | area 53: one of seven event counters (raised as events happen there, set to 6 once above 5); area 55 adds 1 |
| `$1EF` | `UBYTE` | `spider_realm_score_4` | area 53: one of seven event counters (raised as events happen there, set to 6 once above 5) |
| `$1F0` | `UBYTE` | `spider_realm_score_5` | area 53: one of seven event counters (raised as events happen there, set to 6 once above 5); area 55 adds 1 |
| `$1F1` | `UBYTE` | `spider_realm_score_6` | area 53: one of seven event counters (raised as events happen there, set to 6 once above 5) |
| `$1F2` | `UBYTE` | `unused_1f2` | not referenced by the engine nor by the scripts (static analysis: tools/ecldis.py and the decompiled code) |
| `$1F3` | `UBYTE` | `area53_leave_flag` | area 53: bit 1 set when the party is asked whether to leave |
| `$1F4` | `UBYTE` | `unused_1f4` | not referenced by the engine nor by the scripts (static analysis: tools/ecldis.py and the decompiled code) |
| `$1F5` | `UBYTE` | `testing_ground_state` | area 51: 1/2 while in the testing ground, 0 after it is done; area 56 tests 1 |
| `$1F6` | `UBYTE` | `unused_1f6` | not referenced by the engine nor by the scripts (static analysis: tools/ecldis.py and the decompiled code) |
| `$1F7` | `UBYTE` | `has_safe_passage_ward` | set to 1 in area 51 when the party takes the ward; tested in areas 50 (Kalistes' pets ignore the party), 52, 53, 54, 55; area 55 clears it |
| `$1F8` | `UBYTE` | `testing_barracks_cleared` | area 51: bits for the barracks rooms cleared |
| `$1F9` | `UBYTE` | `testing_ground_events` | area 51 bit flags (pens, Balia's room); area 56 sets bits 16, 32, 64 |
| `$1FA` | `UBYTE` | `testing_trials_done` | area 51: bits for the trial chambers passed (wall, fear, spiders, drider); area 56 sets bit 64 |
| `$1FB` | `UBYTE` | `bane_voice_count` | area 51: counts the answers to the rumbling voice (up to 4) |
| `$1FC` | `UBYTE` | `test_passed` | area 51: set to 1 when the party passes the test |
| `$1FD` | `UBYTE` | `daris_ward_events` | area 51 bits for chasing Daris and the ward of safe passage |
| `$1FE` | `UBYTE` | `kalistes_basin_alarm` | area 51: set to 1 when the basin alarm reveals Kalistes; tested in area 52 |
| `$1FF` | `UBYTE` | `spider_amulets_taken` | area 51: set to 1 when the amulets are taken; spiders spare the party in areas 51/52 |
| `$200` | `UBYTE[3]` | `unused_200` | not referenced by the engine nor by the scripts (static analysis: tools/ecldis.py and the decompiled code) |
| `$203` | `UBYTE` | `testing_ground_resume_event` | event index saved by area 51 (testing ground) before handing off to area 56; both dispatch on it with ON GOTO on return |
| `$204` | `UBYTE` | `parlor_flags_a` | bitmask of one-time events in Kalistes' parlor (area 52): chute, guard room, kitchen trap door, descent |
| `$205` | `UBYTE` | `parlor_flags_b` | bitmask of one-time events in area 52 (teleporter, door, food, scrying mirror, throne); bit 8 also set in area 54 at the feast |
| `$206` | `UBYTE` | `parlor_entry_route` | area 52 entry: 0 via foyer with the ward, 1 via the slave's entrance, 2 dumped in the larder; tested in area 54 |
| `$207` | `UBYTE` | `parlor_small_key_found` | set in area 52 when the small key is found in the throne's arm; tested at the locked door |
| `$208` | `UBYTE` | `kalistes_slain` | set in area 52 when the party wins the fight with Kalistes; tested in areas 6, 7, 8, 12, 20, 23, 28, 29, 36, 40, 41, 43, 50, 53, 55 to change events after her death |
| `$209` | `UBYTE` | `arta_met` | set in area 52 when Storm's companion introduces herself as Arta; tested at the slave pens and in area 54 |
| `$20A` | `UBYTE` | `parlor_flags_c` | bitmask of one-time events in area 52 (slave's entrance greeting, mirror, late worker) |
| `$20B` | `UBYTE` | `parlor_flags_d` | bitmask of area 52 events: female/male slave pens visited, bound slaves, pets room, Kalistes attack |
| `$20C` | `UBYTE` | `parlor_flags_e` | bitmask of area 52 events: throne room viewed and infernal machine room cleared |
| `$20D` | `UBYTE` | `unused_20d` | not referenced by the engine nor by the scripts (static analysis: tools/ecldis.py and the decompiled code) |
| `$20E` | `UBYTE` | `slaves_freed_count` | area 52: counter of the freed slaves, up to 7 |
| `$20F` | `UBYTE` | `trap_door_open` | area 52: the trap door has been opened |
| `$210` | `UBYTE` | `area52_setting` | area 52: set to 35 at the start, never read |
| `$211` | `UBYTE` | `parlor_event_index` | area 52: next event of the parlor sequence, up to 7 |
| `$212` | `UBYTE` | `parlor_resume_event` | event index saved by area 52 (Kalistes' parlor) before jumping to area 54; ON GOTO dispatch on return in both |
| `$213` | `UBYTE` | `web_plain_visited` | set on first arrival in area 53 (landscape of spiderwebs); later entries skip the arrival scene |
| `$214` | `UBYTE` | `assassin_deal_accepted` | set in area 55 when the party agrees to go with the man hired by Daris to the testing grounds; tested in areas 51 and 53 |
| `$215` | `UBYTE` | `dennia_help_agreed` | set in area 55 when the party agrees to help Dennia rescue her son Hern; tested in areas 51 and 53 |
| `$216` | `UBYTE` | `kalistes_eyes_present` | area 53: Kalistes' watcher is present |
| `$217` | `UBYTE` | `locaste_devoured` | set in area 55 when Locaste is devoured by spiders at the parlor wall |
| `$218` | `UBYTE` | `unused_218` | not referenced by the engine nor by the scripts (static analysis: tools/ecldis.py and the decompiled code) |
| `$219` | `UBYTE` | `drow_slave_ally` | 1 when the party accepts the drow slave's offer to sneak them in (area 53), 2 once he has helped inside (areas 52, 54); tested at parlor entry |
| `$21A` | `UBYTE` | `web_plain_resume_event` | event index saved by area 53 before handing off to area 55; both dispatch on it with ON GOTO |
| `$21B` | `UBYTE` | `parlor_wall_entered` | cleared on entering area 55, set when the party reaches/enters Kalistes' parlor wall; area 53 then sends the party to the parlor |
| `$21C` | `UBYTE` | `unused_21c` | not referenced by the engine nor by the scripts (static analysis: tools/ecldis.py and the decompiled code) |
| `$21D` | `UBYTE` | `web_plain_flags_a` | bitmask of one-time events in areas 53/55 (Eyes of Kalistes, drider, patrols, Locaste at the wall) |
| `$21E` | `UBYTE` | `web_plain_flags_b` | bitmask of one-time events in area 53 (cocoons, funnel web dagger, guardshack, weapons cache) |
| `$21F` | `UBYTE` | `web_plain_flags_c` | bitmask of one-time events in area 53 (cocoons, drow guards, elfin chain, fresh dirt, treasures) |
| `$220` | `UBYTE` | `web_plain_flags_d` | bitmask of one-time events in area 53 (brutes, Storm restrained, drider, fights) |
| `$221` | `UBYTE` | `web_plain_flags_e` | bitmask of one-time events in area 53 (drow patrols, captured drow, cave, exit route) |
| `$222` | `UBYTE` | `moander_terrain_zone` | area 31 (Moander's body surface): terrain zone of the current overland square, drives rest encounters |
| `$223` | `UBYTE` | `moander_encounter_steps` | area 31 step counter between random encounter checks, reset after an encounter |
| `$224` | `UBYTE` | `moander_entrance_site` | area 31 sets the index of the entrance site entered on Moander's body; areas 32/33 dispatch on it, area 7 resets it |
| `$225` | `UBYTE` | `moander_sites_done` | area 31 bitmask masking entrance sites already used (e.g. bit 64 after the woman's scream) |
| `$226` | `UBYTE` | `unused_226` | not referenced by the engine nor by the scripts (static analysis: tools/ecldis.py and the decompiled code) |
| `$227` | `UBYTE` | `moander_special_loot_given` | area 31: set the first time a special treasure is handed out, later ones are random |
| `$228` | `UBYTE[5]` | `unused_228` | not referenced by the engine nor by the scripts (static analysis: tools/ecldis.py and the decompiled code) |
| `$22D` | `UBYTE` | `subarea_event_id` | event id passed between an area and its companion program (areas 20/26, 21/27, 28/29, 39/49, 42/48): ON GOSUB/GOTO dispatch on it |
| `$22E` | `UBYTE` | `area_vars_copy_index` | loop index (0..50) of the copy of the 51 area variables $97..$C9 to/from saved_area_vars (areas 20/26, 21/27, 28/29, 39/49, 42/48) |
| `$22F` | `UBYTE` | `area_vars_copy_value` | value temporary of the saved_area_vars copy loop |
| `$230` | `UBYTE` | `recruiter_offer_made` | area 27: a job offer has been made to the party; area 21 clears it |
| `$231` | `UBYTE` | `unused_231` | not referenced by the engine nor by the scripts (static analysis: tools/ecldis.py and the decompiled code) |
| `$232` | `UBYTE` | `moander_body_flags_a` | bitmask of one-time events inside Moander (area 32): brain, mage, young man, Aeghwaet, captives |
| `$233` | `UBYTE` | `elemental_pits_won` | area 32 count of elemental excavation fights won, indexes the monster tables |
| `$234` | `UBYTE` | `moander_body_flags_b` | bitmask of area 32 events (woman freed, altar, belongings, priestess, amphora taken); bit 64 tested in area 31 |
| `$235` | `UBYTE` | `brain_devices_destroyed` | area 32 bitmask of brain device squares already fought |
| `$236` | `UBYTE` | `brain_device_fights` | area 32 count of brain device fights (selects the monster group) |
| `$237` | `UBYTE` | `device_visions_seen` | area 32 count of visions seen by looking into the brain devices (max 3) |
| `$238` | `UBYTE` | `moander_body_flags_c` | bitmask of area 32 events (dragged forward, sacrifice room, umber hulks, hermit) |
| `$239` | `UBYTE` | `moander_pits_cleared` | area 32 bitmask of the elemental pits cleared; value 30 means all done and unlocks Aeghwaet |
| `$23A` | `UBYTE` | `unused_23a` | not referenced by the engine nor by the scripts (static analysis: tools/ecldis.py and the decompiled code) |
| `$23B` | `UBYTE` | `aeghwaet_vials_received` | set in area 32 when Aeghwaet hands over his vials; tested before entering the heart |
| `$23C` | `UBYTE` | `heart_entry_state` | areas 32-33: 1 = need a potion to go on, 2 = the old man was killed |
| `$23D` | `UBYTE` | `unused_23d` | not referenced by the engine nor by the scripts (static analysis: tools/ecldis.py and the decompiled code) |
| `$23E` | `UBYTE` | `tuning_fork_received` | set in area 33 when the Watcher gives the tuning fork |
| `$23F` | `UBYTE` | `moander_body_flags_d` | bitmask of area 32 events (amphora cast into the throat, potion on wall, old man killed) |
| `$240` | `UBYTE` | `heart_resume_event` | event index saved by area 33 (Moander's heart) before jumping to area 35; ON GOTO dispatch in both |
| `$241` | `UBYTE` | `heart_quest_stage` | progress of the heart quest in areas 33/35 (potion drunk, tuning fork given, Watcher lost...), tested for Tanetal events |
| `$242` | `UBYTE` | `watcher_dialogue_stage` | area 33 stage of the meetings with the Watcher (ON GOTO dispatch, incremented after each) |
| `$243` | `UBYTE` | `heart_beat_rate` | area 33 heartbeat value (60 at entry, then from script_temp1), copied into area_var_a0 |
| `$244` | `UBYTE` | `heart_companion_state` | areas 33 and 35: state of a companion met inside the heart (tested before the dialogues, cleared in area 35) |
| `$245` | `UBYTE` | `talisman_of_bane_found` | set in area 33 when the Talisman of Bane is picked up; tested in areas 7, 12, 23, 52 |
| `$246` | `UBYTE` | `muscle_tissue_entered` | area 33: the party has entered the muscle tissue |
| `$247` | `UBYTE[3]` | `unused_247` | not referenced by the engine nor by the scripts (static analysis: tools/ecldis.py and the decompiled code) |
| `$24A` | `UBYTE` | `heart_flags_a` | bitmask of one-time events in area 33 (muscle tissue, cache, vial, potions) |
| `$24B` | `UBYTE` | `heart_flags_b` | bitmask of events in areas 33/35 (organisms, weapons, mouth creature in pouch) |
| `$24C` | `UBYTE` | `heart_flags_c` | bitmask of events in areas 33/35 (Talisman sense, potions, Tanetal agents, fake Tanetal) |
| `$24D` | `UBYTE` | `heart_weapon_flags` | area 33: bits (mask in area_var_a3) of the weapons already found |
| `$24E` | `UBYTE` | `heart_flags_d` | bitmask of events in areas 33/35 (Talisman carried, Watcher met) |
| `$24F` | `UBYTE` | `transform_temple_flags_a` | bitmask of one-time events in area 39 (clerics' leftovers, Vessel of Moander, Temple of Transformation, statues) |
| `$250` | `UBYTE` | `marcus_shal_state` | area 49: 255 after Marcus is beaten, 1 once Shal and Petra are reunited; tested in areas 5, 6, 12, 27, 38, 39, 47 |
| `$251` | `UBYTE` | `transform_temple_flags_b` | bitmask of fights/events in area 39 (vines, red wizards, Black Circle, diagram); bit 2 also in area 49 |
| `$252` | `UBYTE[2]` | `unused_252` | not referenced by the engine nor by the scripts (static analysis: tools/ecldis.py and the decompiled code) |
| `$254` | `UBYTE` | `crystal_search_countdown` | 1 when Elminster distracts Gothmenes (area 37), counted up in area 45 until he returns at 6; 255 once the crystal is taken; tested in 47 |
| `$255` | `UBYTE` | `bat_swarm_pending` | area 45: a bat swarm attack is pending, cleared when it is fought; area 46 tests it |
| `$256` | `UBYTE` | `crystal_ring_worn` | set in areas 37/45/46 when a character puts on the crystal ring; tested by the objects-of-power scenes |
| `$257` | `UBYTE` | `pit_fiend_waves` | area 45 count of fiend waves from the pit (indexes the monsters, max 4); tested with the Tantalus clock in 45/46 |
| `$258` | `UBYTE` | `whispers_heard` | area 37: whisper state 0..2 (set at random, tested before an event); area 45 clears it and tests 1 |
| `$259` | `UBYTE` | `gothmenes_palace_flags` | bitmask of one-time events in area 46 (objects of power, beholders, ambush) |
| `$25A` | `UBYTE[2]` | `unused_25a` | not referenced by the engine nor by the scripts (static analysis: tools/ecldis.py and the decompiled code) |
| `$25C` | `UBYTE` | `evil_command_choice` | area 47: 1 or 2, selects the branch of an ON GOTO |
| `$25D` | `UBYTE` | `objects_of_power_held` | area 37 sets it when the party holds the three objects of power; areas 45 and 46 test and clear it |
| `$25E` | `UBYTE` | `silk_ally_state` | Silk the drow: 1 joined the party (area 40), 2 left, 3 after the swanmay prison (area 43); tested in 40, 43, 53 |
| `$25F` | `UBYTE` | `unused_25f` | not referenced by the engine nor by the scripts (static analysis: tools/ecldis.py and the decompiled code) |
| `$260` | `UBYTE` | `drow_city_flags_a` | bitmask of one-time events in areas 40/43 (temple, fountain, iron medallion, barracks, bridge, vials); tested in 28 |
| `$261` | `UBYTE` | `drow_city_flags_b` | bitmask of one-time events in areas 40/43 (ceremony, pens, spiders, golem, letter, prison) |
| `$262` | `UBYTE` | `drow_guards_beaten` | bitmask of drow guard groups defeated in areas 40/43 |
| `$263` | `UBYTE` | `drow_chests_opened` | area 40 bitmask of chests whose lock was picked |
| `$264` | `UBYTE` | `drow_alarm_level` | areas 40/43 count of patrols met; at 4 (2 in 43) the random encounter strength starts rising |
| `$265` | `UBYTE` | `drow_ceremony_running` | area 40: the drow temple ceremony is still in progress |
| `$266` | `UBYTE[7]` | `unused_266` | not referenced by the engine nor by the scripts (static analysis: tools/ecldis.py and the decompiled code) |
| `$26D` | `UBYTE` | `drow_temple_flags_a` | bitmask of one-time events in area 41 (dungeon items, vial theft, candidate at the altar) |
| `$26E` | `UBYTE` | `party_captured` | area 41: the party has been captured and thrown in the cells |
| `$26F` | `UBYTE` | `priest_suspicious` | set in area 44 when the priest's question is failed and guards are called; tested in area 41 |
| `$270` | `UBYTE` | `traned_in_party` | 1 when Traned joins (areas 41/44), 0 when he leaves the party (area 41); tested for his dialogue |
| `$271` | `UBYTE` | `unused_271` | not referenced by the engine nor by the scripts (static analysis: tools/ecldis.py and the decompiled code) |
| `$272` | `UBYTE` | `slave_groups_freed` | bitmask of slave groups rescued in areas 41/44 |
| `$273` | `UBYTE` | `unused_273` | not referenced by the engine nor by the scripts (static analysis: tools/ecldis.py and the decompiled code) |
| `$274` | `UBYTE` | `vial_stolen` | set in area 41 when the vial is stolen from the attendant; tested when freeing the slaves |
| `$275` | `UBYTE` | `slaves_rescue_started` | set in areas 41/44 when the party starts freeing slaves; tested when calling them out |
| `$276` | `UBYTE` | `drow_temple_flags_b` | bitmask of events in areas 41/44 (attendant alarm, map, oracle visits, slave advice) |
| `$277` | `UBYTE` | `oracle_visited` | set in area 41 on the first visit to the oracle; later visits get other replies |
| `$278` | `UBYTE` | `night_spawn_portals_closed` | set in area 41 when the statue's hands are smashed and the portals go dark; then the portal to Kalistes' realm opens |
| `$279` | `UBYTE` | `proclamation_heard` | area 44: the steward's proclamation has been read |
| `$27A` | `UBYTE` | `drow_temple_flags_c` | bitmask of events in areas 41/44 (tingle trap, slave thanks, map, assassin answer) |
| `$27B` | `UBYTE` | `drow_temple_resume_event` | event index saved by area 41 before jumping to area 44; ON GOTO dispatch in both |
| `$27C` | `UBYTE` | `phlan_reunion_count` | count of old-friend meetings on the peaceful Phlan streets (area 13, max 5); area 12 dispatches on it |
| `$27D` | `UBYTE[104]` | `unused_27d` | not referenced by the engine nor by the scripts (static analysis: tools/ecldis.py and the decompiled code) |
| `$2E5` | `UBYTE` | `debug_menu_flag` | area 1 (test area): set and cleared by the test menu |
| `$2E6` | `UBYTE` | `jumper_menu_choice` | debug JUMPER (area 1): last chosen action (jump, train, go to ECL), dispatched by ON GOTO |
| `$2E7` | `UBYTE[7]` | `unused_2e7` | not referenced by the engine nor by the scripts (static analysis: tools/ecldis.py and the decompiled code) |
| `$2EE` | `UBYTE` | `bane_crystal_destroyed` | set to 255 in area 47 when Bane's crystal turns to dust (end game); tested for 255 in areas 8, 12, 13, 15, 47; area 6 compares it with 1, never true |
| `$2EF` | `UBYTE[97]` | `script_strings` | string variables of the scripts (operand type $81, NUL ended): $2EF, $2F9, $303, $30D, $317, $32B, $33F, texts up to 21 characters (through $34F); areas 24/25 also keep their variables $9A..$A7 in $2EF..$2FC while the other one of the pair runs |
| `$350` | `UBYTE[53]` | `unused_350` | not referenced by the scripts nor by the engine (saved with the game) |
| `$385` | `UBYTE[51]` | `saved_area_vars` | 51-byte table: areas 20/26, 21/27, 28/29, 39/49, 42/48 copy $97..$C9 here before NEW ECL to the companion program and back at its start; area 45 uses the first 41 bytes for $98..$C0 (going to area 46) |
| `$3B8` | `UBYTE[49]` | `unused_3b8` | not referenced by the engine nor by the scripts (static analysis: tools/ecldis.py and the decompiled code) |
| `$3E9` | `UBYTE[16]` | `saved_area_vars_short` | 16-byte table holding $98..$A7 across the area pairs 33/35, 41/44, 51/56, 52/54, 53/55 |
| `$3F9` | `UBYTE[9]` | `unused_3f9` | not referenced by the engine nor by the scripts (static analysis: tools/ecldis.py and the decompiled code) |

## `Gadget` ($20 byte)

User interface gadget (GadgetTable, $20 bytes each): the handler of its class receives the messages (1 draw, 2 click, ...).

| Offset | Tipo | Campo | Significato |
|---|---|---|---|
| `$00` | `GadgetHandler *` | `handler` | message handler (function) |
| `$04` | `GadgetCallback *` | `callback` | callback of the owner (function) |
| `$08` | `WORD *` | `value` | pointer to the value it edits |
| `$0C` | `char *` | `text` | pointer to the label text (GMSG_TEXT sets it and marks the gadget to redraw) |
| `$10` | `WORD` | `top` | row of the top left corner, virtual coordinates (rows first, as in all the gadget code) |
| `$12` | `WORD` | `left` | column of the top left corner, virtual coordinates |
| `$14` | `WORD` | `pointer_image` | mouse pointer shown over the gadget (0: the normal one; GMSG_POINTER sets it, WaitGadgetEvent shows it) |
| `$16` | `WORD` | `height` | area: rows covered (virtual units); radio group: number of buttons; radio button / check box: cells added to the label in the hit test (horizontal); slider: length of the bar; button: label colour when disabled; label: argument of the format |
| `$18` | `WORD` | `width` | area: columns covered (virtual units); button drawn as a bar: middle pieces (cells); radio group: button selected; slider: number of values |
| `$1A` | `UWORD` | `picture` | picture: resource library << 10 \| number of the first picture (0: the default of the class); button: -1 label only, < -1 a bar of width pieces (-picture gives library and first piece) |
| `$1C` | `UBYTE` | `flags` | GADF_*: $01 disabled, $02 hidden, $04 on, $08 pressed, $10 exit, $20 underlined hotkey, $40 horizontal, $80 drawn (cleared: to be redrawn) |
| `$1D` | `UBYTE` | `hotkey` | hotkey of the gadget (HotkeyMatches) |
| `$1E` | `UBYTE` | `hotkey2` | second hotkey (HotkeyMatches) |
| `$1F` | `UBYTE` | `colour` | label colour, paper << 4 \| ink (COLOUR_PAIR; 0: black on white); disabled: dark grey ink |

## `TextLine` ($2E byte)

One line of a text list shown by ListMenu (character sheets, effect lists): allocated from TextListPool by PoolAlloc and AddTextListLine.

| Offset | Tipo | Campo | Significato |
|---|---|---|---|
| `$00` | `char[41]` | `text` | text of the line (up to 40 characters + NUL) |
| `$29` | `UBYTE` | `header` | non zero: a heading that cannot be chosen (a menu title, a spell level, a character name in the effect list) |
| `$2A` | `TextLine *` | `next` | next line |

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
| `CL_KNIGHT` | 1 | knight (ClassNames): a warrior class no PoD character can take |
| `CL_FIGHTER` | 2 | fighter |
| `CL_PALADIN` | 3 | paladin |
| `CL_RANGER` | 4 | ranger |
| `CL_MAGE` | 5 | magic-user |
| `CL_THIEF` | 6 | thief |
| `EF_BLESSED` | 1 | effect $01: the bless spell (EffectNames entry, DATA $71FA8) |
| `EF_CURSED` | 2 | effect $02: the curse spell (reverse of bless) (EffectNames entry, DATA $71FA8) |
| `EF_HARRASSED_BY_SNAKES` | 3 | effect $03: held by the snake charm spell (EffectNames entry, DATA $71FA8) |
| `EF_DISPELLING_EVIL` | 4 | effect $04: the dispel evil spell is active (EffectNames entry, DATA $71FA8) |
| `EF_DETECTING_MAGIC` | 5 | effect $05: the detect magic spell is active (EffectNames entry, DATA $71FA8) |
| `EF_IMMUNE_TO_ELECTRICITY` | 6 | effect $06: protection against lightning (EffectNames entry, DATA $71FA8) |
| `EF_PROTECTED_FROM_EVIL` | 8 | effect $08: the protection from evil spell (EffectNames entry, DATA $71FA8) |
| `EF_PROTECTED_FROM_GOOD` | 9 | effect $09: the protection from good spell (EffectNames entry, DATA $71FA8) |
| `EF_RESISTANT_TO_COLD` | 10 | effect $0A: the resist cold spell (EffectNames entry, DATA $71FA8) |
| `EF_CHARMED` | 11 | effect $0B: under a charm (charm person / monster) (EffectNames entry, DATA $71FA8) |
| `EF_ENLARGED` | 12 | effect $0C: the enlarge spell (EffectNames entry, DATA $71FA8) |
| `EF_BARKSKIN` | 13 | effect $0D: the barkskin spell (EffectNames entry, DATA $71FA8) |
| `EF_FRIENDLY` | 14 | effect $0E: the friends spell (EffectNames entry, DATA $71FA8) |
| `EF_SLOW_POISON` | 15 | effect $0F: the slow poison spell (EffectNames entry, DATA $71FA8) |
| `EF_READING_MAGIC` | 16 | effect $10: the read magic spell is active (EffectNames entry, DATA $71FA8) |
| `EF_SHIELDED` | 17 | effect $11: the shield spell (EffectNames entry, DATA $71FA8) |
| `EF_ABLE_TO_FIND_TRAPS` | 19 | effect $13: the find traps spell (EffectNames entry, DATA $71FA8) |
| `EF_FIRE_RESISTANT_SPELL` | 20 | effect $14: fire resistance from a spell (EffectNames entry, DATA $71FA8) |
| `EF_SILENCED` | 21 | effect $15: under the silence spell (EffectNames entry, DATA $71FA8) |
| `EF_CARRIES_SPIRITUAL_HAMMER` | 23 | effect $17: holds the hammer conjured by the spiritual hammer spell (EffectNames entry, DATA $71FA8) |
| `EF_SEES_INVISIBLE` | 24 | effect $18: can see invisible things (detect invisibility) (EffectNames entry, DATA $71FA8) |
| `EF_INVISIBLE_SPELL` | 25 | effect $19: invisibility given by a spell (EffectNames entry, DATA $71FA8) |
| `EF_BEFUDDLED` | 27 | effect $1B: a spell has muddled his wits (EffectNames entry, DATA $71FA8) |
| `EF_DUPLICATED` | 28 | effect $1C: under a mirror image spell (images of himself) (EffectNames entry, DATA $71FA8) |
| `EF_WEAKENED` | 29 | effect $1D: the ray of enfeeblement spell (EffectNames entry, DATA $71FA8) |
| `EF_NAUSEATED` | 30 | effect $1E: the stinking cloud: sick, cannot act well (EffectNames entry, DATA $71FA8) |
| `EF_HELPLESS` | 31 | effect $1F: helpless: cannot act at all (EffectNames entry, DATA $71FA8) |
| `EF_BLIND` | 33 | effect $21: lost his sight (blindness) (EffectNames entry, DATA $71FA8) |
| `EF_DISEASED` | 34 | effect $22: has a disease (EffectNames entry, DATA $71FA8) |
| `EF_CONFUSED` | 35 | effect $23: the confusion spell (EffectNames entry, DATA $71FA8) |
| `EF_ACCURSED` | 36 | effect $24: the bestow curse spell (EffectNames entry, DATA $71FA8) |
| `EF_BLINKING` | 37 | effect $25: the blink spell (EffectNames entry, DATA $71FA8) |
| `EF_STRENGTHENED` | 38 | effect $26: the strength spell (EffectNames entry, DATA $71FA8) |
| `EF_HASTENED` | 39 | effect $27: the haste spell (EffectNames entry, DATA $71FA8) |
| `EF_PROTECTED_FROM_NORMAL_MISSILES` | 41 | effect $29: the protection from normal missiles spell (EffectNames entry, DATA $71FA8) |
| `EF_SLOWED` | 42 | effect $2A: the slow spell (EffectNames entry, DATA $71FA8) |
| `EF_PROTECTED_FROM_EVIL_10FT` | 45 | effect $2D: the protection from evil spell over a 10-foot radius (EffectNames entry, DATA $71FA8) |
| `EF_PROTECTED_FROM_GOOD_10FT` | 46 | effect $2E: the protection from good spell over a 10-foot radius (EffectNames entry, DATA $71FA8) |
| `EF_AFFECTED_BY_PRAYER` | 49 | effect $31: the prayer spell (EffectNames entry, DATA $71FA8) |
| `EF_FIRE_SHIELD_HOT_FLAMES` | 50 | effect $32: the fire shield spell, hot-flame variant (EffectNames entry, DATA $71FA8) |
| `EF_HELD` | 52 | effect $34: held (hold person / monster) (EffectNames entry, DATA $71FA8) |
| `EF_ASLEEP` | 53 | effect $35: put to sleep (sleep spell) (EffectNames entry, DATA $71FA8) |
| `EF_FIRE_SHIELD_COLD_FLAMES` | 54 | effect $36: the fire shield spell, cold-flame variant (EffectNames entry, DATA $71FA8) |
| `EF_POISONED` | 55 | effect $37: poisoned (EffectNames entry, DATA $71FA8) |
| `EF_INVISIBLE_RING` | 56 | effect $38: invisibility given by a ring (EffectNames entry, DATA $71FA8) |
| `EF_WITHIN_GLOBE_OF_INVULNERABILITY` | 57 | effect $39: the globe of invulnerability spell (EffectNames entry, DATA $71FA8) |
| `EF_FIRE_RESISTANT_RING` | 61 | effect $3D: fire resistance from a ring (EffectNames entry, DATA $71FA8) |
| `EF_IN_MINOR_GLOBE_OF_INVULNERABILITY` | 63 | effect $3F: the minor globe of invulnerability spell (EffectNames entry, DATA $71FA8) |
| `EF_MENTALLY_ENFEEBLED` | 68 | effect $44: the feeblemind spell (EffectNames entry, DATA $71FA8) |
| `EF_INVISIBLE_TO_ANIMALS` | 69 | effect $45: the invisibility to animals spell (EffectNames entry, DATA $71FA8) |
| `EF_MAGICALLY_HIGHLIGHTED` | 71 | effect $47: outlined by the faerie fire spell (EffectNames entry, DATA $71FA8) |
| `EF_IMMUNE_TO_DRAGON_BREATH` | 73 | effect $49: protection against dragon breath (EffectNames entry, DATA $71FA8) |
| `EF_WEARING_MAGICAL_BOOTS` | 74 | effect $4A: wears boots with a magical power (EffectNames entry, DATA $71FA8) |
| `EF_IMMUNE_TO_DISEASE` | 76 | effect $4C: protection against disease (EffectNames entry, DATA $71FA8) |
| `EF_CONFUSED_BERSERK` | 77 | effect $4D: confusion that turns into a fighting rage (second entry with the confusion label) (EffectNames entry, DATA $71FA8) |
| `EF_CARRYING_MAGICAL_STONE` | 78 | effect $4E: carries a magical stone (EffectNames entry, DATA $71FA8) |
| `EF_WEARING_MAGICAL_CLOAK` | 89 | effect $59: wears a cloak with a magical power (EffectNames entry, DATA $71FA8) |
| `EF_IMMUNE_TO_FEAR` | 92 | effect $5C: protection against fear (EffectNames entry, DATA $71FA8) |
| `EF_IMMUNE_TO_FIRE` | 93 | effect $5D: protection against fire (EffectNames entry, DATA $71FA8) |
| `EF_IMMUNE_TO_COLD` | 98 | effect $62: protection against cold (EffectNames entry, DATA $71FA8) |
| `EF_STUNNED` | 106 | effect $6A: stunned (power word stun) (EffectNames entry, DATA $71FA8) |
| `EF_BERSERK` | 107 | effect $6B: in a battle rage (EffectNames entry, DATA $71FA8) |
| `EF_FRIGHTENED` | 111 | effect $6F: struck by fear (EffectNames entry, DATA $71FA8) |
| `EF_GIANT_STRENGTH` | 113 | effect $71: the strength of a giant (potion or girdle) (EffectNames entry, DATA $71FA8) |
| `EF_VORPAL_WEAPON` | 115 | effect $73: a vorpal weapon (EffectNames entry, DATA $71FA8) |
| `EF_RESIST_FIRE_DRUID` | 119 | effect $77: the druid's resist fire spell (EffectNames entry, DATA $71FA8) |
| `EF_FIRE_TOUCH` | 121 | effect $79: burning hands that hurt on touch (fire touch) (EffectNames entry, DATA $71FA8) |
| `EF_IRON_SKIN` | 122 | effect $7A: the iron skin spell (EffectNames entry, DATA $71FA8) |
| `EF_SHIELDED_BY_MIND_BLANK` | 123 | effect $7B: protected by the mind blank spell (EffectNames entry, DATA $71FA8) |
| `GM_PARTY_MENU` | 0 | GameMode: party/load menu |
| `GM_SHOP` | 1 | GameMode: shop or temple |
| `GM_CAMP` | 2 | GameMode: camp |
| `GM_OVERLAND` | 3 | GameMode: overland map |
| `GM_EXPLORE` | 4 | GameMode: exploring an area (3D view) |
| `GM_COMBAT` | 5 | GameMode: combat |
| `GM_AFTER_COMBAT` | 6 | GameMode: after the combat (treasure) |
| `GM_VAULT` | 10 | GameMode: vault |
