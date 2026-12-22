/*
 * boss.h - What Sonic 2's bosses share (boss.c): their variables in RAM, the hits, the end, the
 * children sprites' fields.
 */
#ifndef S2_BOSS_H
#define S2_BOSS_H

#include "objops.h"

#define PlayLevelMusic          0x00F626u
#define LoadPLC_AnimalExplosion 0x00F62Eu
#define Boss_CollisionRoutine   W(0xF73F)
#define Boss_AnimationArray     W(0xF740)
#define Boss_X_pos              W(0xF750)
#define Boss_Y_pos              W(0xF754)
#define Boss_X_vel              W(0xF758)
#define Boss_Y_vel              W(0xF75A)
#define Boss_Countdown          W(0xF75C)
#define Boss_defeated_flag      W(0xF7A7)
#define Camera_Max_X_pos        W(0xEECA)
#define Screen_Shaking_Flag     W(0xEEBD)

enum { o_boss_subtype = 0x0A, m_frame = 0x0B, m_width = 0x0E, m_children = 0x0F, m_sub2_x = 0x10,
       m_sub2_y = 0x12, m_height = 0x14, m_sub2_frame = 0x15, m_sub3_x = 0x16, m_sub3_y = 0x18,
       m_sub3_frame = 0x1B, m_sub4_x = 0x1C, m_sub4_y = 0x1E, m_sub4_frame = 0x21, m_sub5_x = 0x22,
       m_sub5_y = 0x24, m_sub5_frame = 0x27, o_flash = 0x14, o_boss_routine = 0x26, o_hits = 0x32 };

/* The hits as every boss counts them, up to its routine `over`: a flash of `time` frames, then
 * its collision again. True with none left (the boss's own end follows). */
bool boss_hits(uint8_t over, uint8_t time, uint8_t collision);

/* A frame of that flash, with its timer at `timer`; the first, with a sound. True at its end. */
bool boss_flash(uint32_t timer, uint8_t time, uint8_t collision);

/* 1000 points, the explosions' time, the routine for them; then the capsule's art */
void boss_defeat(uint8_t routine);
void boss_capsule_art(void);

/* The object at the boss's place, up and down on a sine */
void boss_float(void);

/* The object at the boss's place (y first) */
void boss_place(void);

/* boss_x, boss_y from their speeds; the parts by the scripts at `scripts` */
void abi_Boss_MoveObject(void);
void abi_AnimateBoss(void);
void abi_Boss_LoadExplosion(void);
static inline void animate_boss(uint32_t scripts) { A[1] = scripts; abi_AnimateBoss(); }

/* A part that fell off: its long y at `y`, its speed at `vel`, onto its sprite's y */
void boss_part_falls(uint32_t y, uint32_t vel, uint32_t part_y, uint16_t floor);

/* The whole object `from` to the new one at a1 */
void boss_copy(uint32_t from);

/* The level's music and the animals' art again */
void boss_music_back(void);

#endif
