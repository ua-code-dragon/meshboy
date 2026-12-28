#ifndef TOUCHCAL_H
#define TOUCHCAL_H
/*
 * Resistive touch calibration: raw XPT2046 (rx = 0xD0 conversion, ry = 0x90
 * conversion, same as vendor TFT_eSPI getTouchRaw) -> display pixels.
 *
 * Transform: full 2-D affine, x = a*rx + b*ry + c, y = d*rx + e*ry + f,
 * fitted by least squares over >= 5 targets. Justification: an affine map
 * covers axis swap (MV rotation), mirroring, per-axis scale/offset and the
 * small shear typical of resistive film placement, while 5 well-separated
 * targets leave 2 residual degrees of freedom per axis to expose a bad tap.
 */
#include <stdbool.h>
#include <stdint.h>

#define TOUCHCAL_VERSION 1

typedef struct {
    float a, b, c, d, e, f;
} touch_affine_t;

typedef enum {
    TCAL_SRC_NONE = 0,
    TCAL_SRC_VENDOR_DEFAULT = 1, /* factory PICO_3.5.ino calData, not this unit */
    TCAL_SRC_USER = 2,           /* measured on this unit */
} tcal_source_t;

/* Plain-old-data record stored in flash (persist layer adds header + CRC). */
typedef struct {
    uint16_t version;
    uint8_t rotation;   /* 1 = landscape, MADCTL 0x28 (vendor setRotation(1)) */
    uint8_t source;     /* tcal_source_t */
    uint8_t npoints;
    uint8_t pad[3];
    touch_affine_t m;
    float rms_err_px;
    float max_err_px;
    uint16_t z_threshold;
    uint16_t width, height;
    uint16_t pad2;
} touch_cal_t;

/* Least-squares fit. Returns false if the system is singular (n < 3 or
 * collinear points). */
bool touchcal_solve(const float *rx, const float *ry, const float *dx, const float *dy, int n,
                    touch_affine_t *out);
void touchcal_apply(const touch_affine_t *m, float rx, float ry, float *x, float *y);
/* Residuals of the fit on its own points. worst may be NULL. */
void touchcal_residuals(const touch_affine_t *m, const float *rx, const float *ry,
                        const float *dx, const float *dy, int n, float *rms, float *max,
                        int *worst);
/* Leave-one-out check: for each target i, fit on the other n-1 targets and
 * predict target i. A single bad tap barely moves the full fit (high
 * leverage at corners) but produces a large LOO error, so this is the
 * acceptance metric. Returns false if any sub-fit is singular. */
bool touchcal_loo(const float *rx, const float *ry, const float *dx, const float *dy, int n,
                  float *max_err, int *worst);
/* Sanity: non-degenerate, per-axis scale within [0.02, 1.0] px per raw count. */
bool touchcal_plausible(const touch_affine_t *m);
/* Vendor fallback: factory firmware calData {192, 3590, 335, 3362, 1}
 * (TFT_eSPI convertRawXY with rotate flag): x = (ry-192)*480/3590,
 * y = (rx-335)*320/3362. */
void touchcal_vendor_default(touch_cal_t *cal, uint16_t z_threshold);
bool touchcal_record_valid(const touch_cal_t *cal);

/* Verification bookkeeping */
typedef struct {
    float err_sum, err_max;
    uint16_t n, within;
    float tol_px;
} touch_verify_t;
void touchverify_init(touch_verify_t *v, float tol_px);
void touchverify_add(touch_verify_t *v, float tx, float ty, float mx, float my, float *err);
/* Percentage of taps within tolerance (0..100). */
float touchverify_pct(const touch_verify_t *v);
bool touchverify_pass(const touch_verify_t *v, float required_pct);
#endif
