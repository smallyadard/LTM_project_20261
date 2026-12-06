#ifndef PARAMS_H
#define PARAMS_H
#include <stddef.h>
#include "common/types.h"

/* Kiem tra va doc tham so nguoi dung nhap. Dung chung cho controller (kiem tra truoc khi gui)
 * va thiet bi (phan tich lenh). Dinh dang thoi gian: "HH:MM" (00:00 .. 23:59). */

/* "HH:MM" -> phut ke tu 0h. 0: ok, -1: sai. */
int params_parse_hhmm(const char *s, int *minute);

/* Danh sach khoang gio "HH:MM-HH:MM,HH:MM-HH:MM" (toi da MAX_SCHEDULES, start != end).
 * Chuoi rong = khong co khoang nao. Ghi vao a->ranges va a->range_count. 0/-1 */
int params_parse_ranges(const char *s, aerator_params_t *a);

/* Danh sach thoi diem "HH:MM,HH:MM" (toi da MAX_SCHEDULES). Chuoi rong = khong co. 0/-1 */
int params_parse_times(const char *s, feeder_params_t *f);

/* So thuc trong [lo, hi], khong duoc la nan/vo cung. 0/-1 */
int params_parse_number(const char *s, double lo, double hi, double *out);

/* Dinh dang nguoc lai, dung cho lenh INFO. out phai du lon. 0/-1 */
int params_format_hhmm(int minute, char *out, size_t n);
int params_format_ranges(const aerator_params_t *a, char *out, size_t n);   /* "HH:MM-HH:MM,..." */
int params_format_times(const feeder_params_t *f, char *out, size_t n);     /* "HH:MM,..." */

#endif
