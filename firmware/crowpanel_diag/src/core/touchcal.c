#include "touchcal.h"
#include <math.h>
#include <string.h>

/* Solve 3x3 linear system by Gaussian elimination with partial pivoting. */
static bool solve3(double m[3][4], double out[3])
{
    for (int col = 0; col < 3; col++) {
        int piv = col;
        for (int r = col + 1; r < 3; r++) {
            if (fabs(m[r][col]) > fabs(m[piv][col])) {
                piv = r;
            }
        }
        if (fabs(m[piv][col]) < 1e-12) {
            return false;
        }
        if (piv != col) {
            for (int k = 0; k < 4; k++) {
                double t = m[col][k];
                m[col][k] = m[piv][k];
                m[piv][k] = t;
            }
        }
        for (int r = 0; r < 3; r++) {
            if (r == col) continue;
            double f = m[r][col] / m[col][col];
            for (int k = col; k < 4; k++) {
                m[r][k] -= f * m[col][k];
            }
        }
    }
    for (int i = 0; i < 3; i++) {
        out[i] = m[i][3] / m[i][i];
    }
    return true;
}

bool touchcal_solve(const float *rx, const float *ry, const float *dx, const float *dy, int n,
                    touch_affine_t *out)
{
    if (n < 3) {
        return false;
    }
    /* centre raw coordinates for numerical conditioning */
    double mx = 0, my = 0;
    for (int i = 0; i < n; i++) {
        mx += rx[i];
        my += ry[i];
    }
    mx /= n;
    my /= n;
    double sxx = 0, sxy = 0, syy = 0, sx = 0, sy = 0;
    double bx[3] = {0, 0, 0}, by[3] = {0, 0, 0};
    for (int i = 0; i < n; i++) {
        double u = rx[i] - mx, v = ry[i] - my;
        sxx += u * u;
        sxy += u * v;
        syy += v * v;
        sx += u;
        sy += v;
        bx[0] += u * dx[i];
        bx[1] += v * dx[i];
        bx[2] += dx[i];
        by[0] += u * dy[i];
        by[1] += v * dy[i];
        by[2] += dy[i];
    }
    double A[3][4] = {{sxx, sxy, sx, bx[0]}, {sxy, syy, sy, bx[1]}, {sx, sy, (double)n, bx[2]}};
    double B[3][4] = {{sxx, sxy, sx, by[0]}, {sxy, syy, sy, by[1]}, {sx, sy, (double)n, by[2]}};
    double px[3], py[3];
    if (!solve3(A, px) || !solve3(B, py)) {
        return false;
    }
    /* un-centre: x = a*(rx-mx) + b*(ry-my) + c0 */
    out->a = (float)px[0];
    out->b = (float)px[1];
    out->c = (float)(px[2] - px[0] * mx - px[1] * my);
    out->d = (float)py[0];
    out->e = (float)py[1];
    out->f = (float)(py[2] - py[0] * mx - py[1] * my);
    return true;
}

void touchcal_apply(const touch_affine_t *m, float rx, float ry, float *x, float *y)
{
    *x = m->a * rx + m->b * ry + m->c;
    *y = m->d * rx + m->e * ry + m->f;
}

void touchcal_residuals(const touch_affine_t *m, const float *rx, const float *ry,
                        const float *dx, const float *dy, int n, float *rms, float *max,
                        int *worst)
{
    double s2 = 0;
    float mx = 0;
    int w = -1;
    for (int i = 0; i < n; i++) {
        float x, y;
        touchcal_apply(m, rx[i], ry[i], &x, &y);
        float e = sqrtf((x - dx[i]) * (x - dx[i]) + (y - dy[i]) * (y - dy[i]));
        s2 += (double)e * e;
        if (e > mx) {
            mx = e;
            w = i;
        }
    }
    *rms = (n > 0) ? (float)sqrt(s2 / n) : 0.0f;
    *max = mx;
    if (worst) {
        *worst = w;
    }
}

bool touchcal_loo(const float *rx, const float *ry, const float *dx, const float *dy, int n,
                  float *max_err, int *worst)
{
    float sx[16], sy[16], tx[16], ty[16];
    float mx = 0.0f;
    int w = -1;
    if (n < 4 || n > 16) {
        return false;
    }
    for (int i = 0; i < n; i++) {
        int k = 0;
        for (int j = 0; j < n; j++) {
            if (j == i) continue;
            sx[k] = rx[j];
            sy[k] = ry[j];
            tx[k] = dx[j];
            ty[k] = dy[j];
            k++;
        }
        touch_affine_t m;
        if (!touchcal_solve(sx, sy, tx, ty, k, &m)) {
            return false;
        }
        float x, y;
        touchcal_apply(&m, rx[i], ry[i], &x, &y);
        float e = sqrtf((x - dx[i]) * (x - dx[i]) + (y - dy[i]) * (y - dy[i]));
        if (e > mx) {
            mx = e;
            w = i;
        }
    }
    *max_err = mx;
    if (worst) {
        *worst = w;
    }
    return true;
}

bool touchcal_plausible(const touch_affine_t *m)
{
    float det = m->a * m->e - m->b * m->d;
    float sx = sqrtf(m->a * m->a + m->b * m->b);
    float sy = sqrtf(m->d * m->d + m->e * m->e);
    if (!isfinite(det) || fabsf(det) < 1e-4f) {
        return false;
    }
    return sx >= 0.02f && sx <= 1.0f && sy >= 0.02f && sy <= 1.0f && isfinite(m->c) &&
           isfinite(m->f);
}

void touchcal_vendor_default(touch_cal_t *cal, uint16_t z_threshold)
{
    memset(cal, 0, sizeof(*cal));
    cal->version = TOUCHCAL_VERSION;
    cal->rotation = 1;
    cal->source = TCAL_SRC_VENDOR_DEFAULT;
    cal->npoints = 4;
    cal->m.a = 0.0f;
    cal->m.b = 480.0f / 3590.0f;
    cal->m.c = -192.0f * 480.0f / 3590.0f;
    cal->m.d = 320.0f / 3362.0f;
    cal->m.e = 0.0f;
    cal->m.f = -335.0f * 320.0f / 3362.0f;
    cal->rms_err_px = -1.0f; /* unknown for this unit */
    cal->max_err_px = -1.0f;
    cal->z_threshold = z_threshold;
    cal->width = 480;
    cal->height = 320;
}

bool touchcal_record_valid(const touch_cal_t *cal)
{
    return cal->version == TOUCHCAL_VERSION && cal->rotation == 1 &&
           (cal->source == TCAL_SRC_USER || cal->source == TCAL_SRC_VENDOR_DEFAULT) &&
           cal->width == 480 && cal->height == 320 && touchcal_plausible(&cal->m);
}

void touchverify_init(touch_verify_t *v, float tol_px)
{
    memset(v, 0, sizeof(*v));
    v->tol_px = tol_px;
}

void touchverify_add(touch_verify_t *v, float tx, float ty, float mx, float my, float *err)
{
    float e = sqrtf((tx - mx) * (tx - mx) + (ty - my) * (ty - my));
    v->n++;
    v->err_sum += e;
    if (e > v->err_max) {
        v->err_max = e;
    }
    if (e <= v->tol_px) {
        v->within++;
    }
    if (err) {
        *err = e;
    }
}

float touchverify_pct(const touch_verify_t *v)
{
    return v->n ? 100.0f * (float)v->within / (float)v->n : 0.0f;
}

bool touchverify_pass(const touch_verify_t *v, float required_pct)
{
    return v->n > 0 && touchverify_pct(v) + 1e-4f >= required_pct;
}
