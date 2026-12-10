/* s21_rec.h -- a session recorded and replayed exactly (s21_rec.c) */
#ifndef S21_REC_H
#define S21_REC_H
#include <stdbool.h>
bool s21_rec_start(const char *path);              /* after the NVRAM is loaded: the recording starts from it */
void s21_rec_frame(int f, int w, int h);           /* each frame, just before it runs: the inputs and the view's size it runs with */
bool s21_rec_copy(const char *dst);                /* the recording so far, copied (a crash, F9) */
int  s21_rep_open(const char *path);               /* loads the recording's NVRAM; its last frame, or -1 */
bool s21_rep_apply(int f, int *w, int *h);         /* frame f's inputs set and its view size; false = past the recording's end */
#endif
