/* import_character.c - module m35fd8 ($35FD8-$36598) of the original program.
 *
 * Characters brought in from other games and saved to disk: the record of
 * an imported character (the layout of the earlier games of the series)
 * is converted field by field into a Player; a character is loaded from
 * a .pc file or an import file; and a character is written to its .pc
 * file (record, items with the contents of the containers, effects).
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"
#include "pod_game.h"
#include "pod_records.h"


/* TryLoadFile: the save disk (lower case), only in the drive it was last
 * found in */
#define DISK_SAVE_FIXED  's'


extern __far char ExtPc[];               /* $3657A file extension of a character */
extern __far char FmtUpdateFile[];       /* $3657D question: overwrite the file? */
extern __far char MsgNewFileName[];      /* $36588 prompt for another file name */

/*
 * ConvertImportCharacter   [$35fd8]
 * Builds the Player pl from an imported record: the same data at other
 * offsets.  The pointers of the record (items, effects, list) are copied
 * too, and the list pointers cleared afterwards; the race is 1-based in
 * the imported format.  The creature flags are not taken over: every
 * imported character is a mammal and a person.  The spell slots of the record have 4 rows of 7
 * levels: rows 0, 1 and 3 become the cleric, druid and magic-user rows
 * (row 2 is skipped, row 3 goes to MinWord(3, 2) = 2).
 */
void ConvertImportCharacter(struct ImportRecord *rec, Player *pl)
{
    int16_t row;

    ClearMem(pl, PLAYER_SIZE);
    CopyBytes(rec->name, pl->name, sizeof(rec->name));
    CopyBytes(rec->ability, pl->ability, sizeof(rec->ability));
    pl->exc_strength      = rec->exc_strength;
    pl->exc_strength_base = rec->exc_strength_base;
    pl->study_prep_hours  = rec->study_prep_hours;
    pl->thac0_base        = rec->thac0_base;
    pl->race              = rec->race;
    pl->char_class        = rec->char_class;
    pl->cure_disease_uses = rec->cure_disease_uses;
    pl->age               = rec->age;
    pl->hp_max            = rec->hp_max;
    pl->combat_size       = rec->combat_size;
    CopyBytes(rec->saving_throw, pl->saving_throw, sizeof(rec->saving_throw));
    pl->movement_base     = rec->movement_base;
    pl->highest_level     = rec->highest_level;
    pl->undead_type       = rec->undead_type;
    CopyBytes(rec->thief_skill, pl->thief_skill, sizeof(rec->thief_skill));
    pl->effects           = rec->effects;
    pl->control           = rec->control;
    CopyBytes(rec->coins, &pl->platinum, sizeof(rec->coins));   /* platinum, gems, jewelry */
    /* 8 bytes: the first former level too (copied again below) */
    CopyBytes(rec->level, pl->level, 8);
    pl->sex               = rec->sex;
    pl->alignment         = rec->alignment;
    pl->attacks_base[0]      = rec->attacks_base[0];
    pl->attacks_base[1]      = rec->attacks_base[1];
    pl->damage_dice_base[0]  = rec->damage_dice_base[0];
    pl->damage_dice_base[1]  = rec->damage_dice_base[1];
    pl->damage_sides_base[0] = rec->damage_sides_base[0];
    pl->damage_sides_base[1] = rec->damage_sides_base[1];
    pl->damage_bonus_base[0] = rec->damage_bonus_base[0];
    pl->damage_bonus_base[1] = rec->damage_bonus_base[1];
    pl->armor_class_base  = rec->armor_class_base;
    pl->id                = rec->id;
    pl->experience        = rec->experience;
    pl->weapon_mask       = rec->weapon_mask;
    pl->hp_base           = rec->hp_base;
    pl->monster_xp        = rec->monster_xp;
    pl->import_ed         = rec->import_ed;
    pl->import_ee         = rec->import_ee;
    pl->icon_head         = rec->icon_head;
    pl->icon_body         = rec->icon_body;
    pl->icon_slot         = rec->icon_slot;
    pl->icon_size         = rec->icon_size;
    CopyBytes(rec->icon_colour, pl->icon_colour, sizeof(rec->icon_colour));
    pl->creature_flags    = rec->creature_flags;
    pl->creature_flags2   = rec->creature_flags2;
    pl->item_count        = rec->item_count;
    pl->items             = rec->items;
    pl->hands_used        = rec->hands_used;
    pl->save_bonus        = rec->save_bonus;
    pl->encumbrance       = rec->encumbrance;
    pl->next              = rec->next;
    pl->turn              = rec->turn;
    pl->magic_resistance  = rec->magic_resistance;
    pl->status            = rec->status;
    pl->active            = rec->active;
    pl->combat_side       = rec->combat_side;
    pl->auto_control      = rec->auto_control;
    pl->thac0             = rec->thac0;
    CopyBytes(rec->armor_class, &pl->armor_class, sizeof(rec->armor_class));  /* front and rear */
    pl->attacks[0]        = rec->attacks[0];
    pl->attacks[1]        = rec->attacks[1];
    pl->damage_dice[0]    = rec->damage_dice[0];
    pl->damage_dice[1]    = rec->damage_dice[1];
    pl->damage_sides[0]   = rec->damage_sides[0];
    pl->damage_sides[1]   = rec->damage_sides[1];
    pl->damage_bonus[0]   = rec->damage_bonus[0];
    pl->damage_bonus[1]   = rec->damage_bonus[1];
    pl->hp                = rec->hp;
    pl->movement          = rec->movement;
    CopyBytes(rec->known_spells, pl->known_spells, sizeof(rec->known_spells));

    for (row = 0; row <= 3; row++) {
        if (row != 2)
            CopyBytes(rec->spells_per_level[row],
                      &pl->spells_per_level[(int32_t)MinWord(row, 2) * 9],
                      sizeof(rec->spells_per_level[row]));
    }

    pl->dual_class_level  = rec->dual_class_level;
    pl->unused_094        = rec->npc_share;
    pl->import_9c         = rec->import_9c;
    pl->import_9d         = rec->import_9d;
    CopyBytes(rec->level_former, pl->level_former, sizeof(rec->level_former));
    pl->unused_0b4        = rec->str_bonus_applies;
    pl->race--;
    pl->turn = NULL;
    pl->next = NULL;
    pl->creature_flags  = CREATURE_MAMMAL;
    pl->creature_flags2 = CREATURE2_PERSON;
}

/*
 * LoadCharacter   [$362b6]
 * Reads the character named file_name into pl, from a .pc file or from
 * an import file as CharacterSource says, and computes its statistics.
 */
void LoadCharacter(char *file_name, Player *pl)
{
    SetMem(pl, PLAYER_SIZE, 0);
    switch (CharacterSource) {
    case SOURCE_SAVE_DISK: LoadPcCharacter(file_name, pl); break;
    case SOURCE_IMPORT:  LoadImportCharacter(file_name, pl); break;
    }
    FlushKeys();
    RecalcStats(pl);
    UpdateClassAbilities(pl);
}

/*
 * WriteCharacterFile   [$36310]
 * Writes LoadTarget to the open file: the Player record (with the
 * number of items in place of the item pointer), each item (with the
 * scrolls inside a container after it), then each effect.  Stops at the
 * first short write; returns true when everything was written.
 */
int8_t WriteCharacterFile(int16_t file)
{
    int16_t count = 0;
    Item *it, *items, *inside;
    Effect *ef;
    int8_t failed;

    for (it = LoadTarget->items; it != NULL; it = it->next)
        count++;
    items = LoadTarget->items;
    LoadTarget->items = LONG_TO_ADDR(Item *, count);    /* the file keeps the count here */
    failed = FILE_WRITE_RECORD(file, LoadTarget, PLAYER_SIZE, Player) != PLAYER_SIZE;
    LoadTarget->items = items;

    for (it = LoadTarget->items; it != NULL && !failed; it = it->next) {
        failed = FILE_WRITE_RECORD(file, &it->type, ITEM_DISK_SIZE, ItemDisk) != ITEM_DISK_SIZE;
        if (!failed && it->type == IT_BUNDLE) {
            inside = it;
            for (LoopCounter = 1; LoopCounter <= (int16_t)it->quantity; LoopCounter++) {
                if (!failed) {
                    inside = inside->contents;
                    failed = FILE_WRITE_RECORD(file, &inside->type, ITEM_DISK_SIZE, ItemDisk)
                             != ITEM_DISK_SIZE;
                }
            }
        }
    }

    for (ef = LoadTarget->effects; ef != NULL && !failed; ef = ef->next)
        failed = FILE_WRITE_RECORD(file, ef, EFFECT_SIZE, Effect) != EFFECT_SIZE;

    return (int8_t)!failed;
}

/*
 * SaveCharacter   [$3643e]
 * Saves pl in a .pc file: file_name when given (no question then),
 * otherwise a name made from the character's name.  If that file exists
 * the player is asked whether to update it, or else for another name
 * (an empty name is asked again; cancelling the input gives up).
 */
void SaveCharacter(Player *pl, char *file_name)
{
    char path[41];
    char question[41];
    int8_t confirmed;

    if (*file_name == '\0') {
        strcpy(path, pl->name);
        MakeFileName(path);
        SetFileExtension(path, ExtPc, 1);
        confirmed = 0;
    } else {
        strcpy(path, file_name);
        SetFileExtension(path, ExtPc, 1);
        confirmed = 1;
    }
    if (!RequestSaveDisk())
        return;

    while (!confirmed && TryLoadFile(DISK_SAVE_FIXED, path, FILE_READ, NULL)) {
        /* the file exists already */
        DrawPlainFrame();
        strcpy(question, FormatText(FmtUpdateFile, pl->name));
        confirmed = AskYesNo(question);
        if (confirmed)
            continue;
        ClearStatusLine();
        do {
            strcpy(path, InputTextLine(MsgNewFileName, COLOUR_NORMAL, 0, 15));
            MakeFileName(path);
        } while (path[0] == '\0' && LastInputAccepted());
        if (!LastInputAccepted())
            return;
        SetFileExtension(path, ExtPc, 1);
    }
    LoadTarget = pl;
    RetryFileAccess(path, FUNCTION_AS(FileCallback, WriteCharacterFile));
}
