#include <math.h>

#include "gamba/x86.h"

/* Sin and Cos from FreeBSD's msun kernels (fdlibm), on nothing but + - * and
 * fmod, which IEEE gives exact answers to: every architecture and libm gets
 * the same bits where its own sin and cos may differ in the last one, and
 * the game's lockstep peers must agree. Rounding to a multiple of pi/2 is
 * the part the libm would do better for arguments in the thousands, which
 * the games' angles are not */

static const double
    invpio2 = 6.36619772367581382433e-01,
    pio2_1 = 1.57079632673412561417e+00,
    pio2_1t = 6.07710050650619224932e-11,
    twopi = 6.28318530717958647693e+00,
    S1 = -1.66666666666666324348e-01, S2 = 8.33333333332248946124e-03, S3 = -1.98412698298579493134e-04,
    S4 = 2.75573137070700676789e-06, S5 = -2.50507602534068634195e-08, S6 = 1.58969099521155010221e-10,
    C1 = 4.16666666666666019037e-02, C2 = -1.38888888888741095749e-03, C3 = 2.48015872894767294178e-05,
    C4 = -2.75573143513906633035e-07, C5 = 2.08757232129817482790e-09, C6 = -1.13596475577881948265e-11;

static double sin_kernel(double x)
{
    double z = x * x, w = z * z, r = S2 + z * (S3 + z * S4) + z * w * (S5 + z * S6);
    return x + z * x * (S1 + z * r);
}

static double cos_kernel(double x)
{
    double z = x * x, w = z * z, r = z * (C1 + z * (C2 + z * C3)) + w * w * (C4 + z * (C5 + z * C6));
    double hz = 0.5 * z, a = 1.0 - hz;
    return a + (((1.0 - a) - hz) + z * r);
}

/* x - n pi/2 within pi/4, and n's quadrant */
static double reduce(double x, int *quadrant)
{
    if (fabs(x) > 1e5)
        x = fmod(x, twopi);
    double n = nearbyint(x * invpio2);
    *quadrant = (int)n & 3;
    return (x - n * pio2_1) - n * pio2_1t;
}

double freebsd_sin(double x)
{
    int q;
    double r = reduce(x, &q);
    return q == 0 ? sin_kernel(r) : q == 1 ? cos_kernel(r) : q == 2 ? -sin_kernel(r) : -cos_kernel(r);
}

double freebsd_cos(double x)
{
    int q;
    double r = reduce(x, &q);
    return q == 0 ? cos_kernel(r) : q == 1 ? -sin_kernel(r) : q == 2 ? -cos_kernel(r) : sin_kernel(r);
}
