/* recompute_stat.h - module m231c2 ($231C2-$23AB6): current abilities
 * after effects and items (strength codes, constitution hit point bonus),
 * damage to a character.
 * Hand-written interface of src/recompute_stat.c. */
#ifndef POD_RECOMPUTE_STAT_H
#define POD_RECOMPUTE_STAT_H

#define DAMAGE_HALF_ON_SAVE 2   /* DamagePlayer: half damage if saved */

/* locals of RecomputeStat, laid out as in the original frame: their
 * addresses go to KeepBestStrength and AddConHitPointBonus */
struct RecomputeStatFrame {
    uint8_t pad;
    uint8_t con_bonus;              /* -$9: constitution hit point bonus */
    struct Effect *eff;             /* -$8 */
    uint8_t cand_exc;               /* -$4: candidate exceptional strength */
    uint8_t best_exc;               /* -$3: best exceptional strength */
    uint8_t cand;                   /* -$2: candidate value */
    uint8_t value;                  /* -$1: best value so far */
};

int8_t StrengthEffectValue(int16_t strength, int16_t exceptional);
void DecodeStrengthValue(struct Effect *effect, uint8_t *strength, uint8_t *exceptional);
int8_t StrengthRaises(Player *pl, int16_t strength, int16_t exceptional, uint8_t *code);
void KeepBestStrength(uint8_t *best_exc, uint8_t *cand_exc, uint8_t *best, uint8_t *cand);
void AddConHitPointBonus(int16_t cls, int16_t levels, uint8_t *bonus, uint8_t *con);
void RecomputeStat(Player *pl, int16_t stat);
void DamagePlayer(Player *pl, int16_t damage, int16_t on_save, int16_t saved);

#endif
