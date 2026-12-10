/* s21_cabinet.h -- Driver's Eyes' Cabinet page: 3D frame rate, text, screen joins, shape, filter, link lights (s21_cabinet.c) */
#ifndef S21_CABINET_H
#define S21_CABINET_H
#include <stdbool.h>
#include "eng_ui.h"
void s21_cabinet_init(void);                          /* after the settings file is loaded */
const eng_ui_page *s21_cabinet_page(void);            /* the menu's Cabinet page */
bool s21_cabinet_hide_pointer(void);
bool s21_cabinet_free_play(void);     /* the Free play row: Start puts the coins in (s21_input.c) */
int  s21_cabinet_rate3d_get(void);    /* Display > 3D frame rate: 0 Arcade, 1 60 fps (engine/eng_ui.h) */
void s21_cabinet_rate3d_set(int on);
double s21_cabinet_dsp_speed(void);   /* the 3D frame rate setting: the DSP speed, 1 / 2 / 4 */
void s21_cabinet_overlay(int x, int y, int w, int h); /* every frame, over the picture (ss22_host_game.overlay) */
#endif
