/* effect_handlers.h - module m26880 ($26880-$27030): the last effect
 * handlers, the table of the handlers, loading the data files.
 * Hand-written interface of src/effect_handlers.c. */
#ifndef POD_EFFECT_HANDLERS_H
#define POD_EFFECT_HANDLERS_H

void EffectArmorClassMinus4(struct Player *pl, struct Effect *ef, int16_t removing);
void EffectResistFireDruid(struct Player *pl, struct Effect *ef, int16_t removing);
void EffectDamageAndHitMinus2(void);
void EffectFireTouch(struct Player *pl, struct Effect *ef, int16_t removing);
void EffectIronSkin(struct Player *pl, struct Effect *ef, int16_t removing);
void EffectMindBlank(void);
void EffectNeedsPlus2Weapon(void);
void EffectAutoSaveDamageBit4(void);
void EmptyEffectHandler5(void);
void EffectToggleItemEffect(struct Player *pl, struct Item *item, int16_t removing);
void InstallEffectHandlers(void);       /* assembler (see effect_handlers.c) */
void StripChar(uint8_t *str, int16_t ch);
void MakeFileName(uint8_t *name);
void SetLoadGroup(int16_t group);
int32_t ReadDataFileBlock(int16_t file);
void LoadDataFile(uint8_t *name, int16_t unused1, int16_t unused2, int16_t entry, uint8_t *size_out, uint8_t *buffer);

#endif
