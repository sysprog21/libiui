/*
 * Dynamic color: a theme from one seed color.
 *
 * The algorithm is that of material-color-utilities (Apache-2.0), scheme
 * TonalSpot at contrast level 0, in single-precision float;
 * docs/dynamic-color.md pins the reference and maps its roles to iui_theme_t.
 * HCT is CAM16 hue and chroma with CIE L* as tone. A palette is one (hue,
 * chroma) pair; the color at a tone is the sRGB color of that hue and chroma at
 * that lightness, or, when the chroma does not fit the sRGB gamut at that tone,
 * the most chromatic in-gamut color of that hue.
 *
 * Nothing here is cached: one theme costs a few dozen solves, so build it when
 * the seed or the mode changes, never per frame.
 */

#include <math.h>
#include <stddef.h>

#include "internal.h"

#ifdef CONFIG_FEATURE_DYNAMIC_COLOR

#define PI_F IUI_PI
#define TWO_PI_F (2.f * PI_F)

/* CAM16 viewing conditions of the reference (D65 white, 200/pi * Y(L*=50) / 100
 * adapting luminance, L*=50 background, average surround). The adapting
 * luminance and the illuminant discount are already folded into the matrices
 * below.
 */
#define VC_AW 29.9809972f
#define VC_NBB 1.01691918f
#define VC_C 0.69f
#define VC_NC 1.f
#define VC_Z 1.90916957f
#define VC_T_INNER 1.13192268f /* 1 / (1.64 - 0.29^n)^0.73 */

/* linear sRGB (0..100) to the cone responses that CAM16 adapts, and back */
static const float k_scaled_from_lin[3][3] = {
    {0.00120083357f, 0.00238969449f, 0.000279574289f},
    {0.000589108665f, 0.00297855026f, 0.000327066610f},
    {0.000101466925f, 0.000536421436f, 0.00329794018f},
};
static const float k_lin_from_scaled[3][3] = {
    {1373.21987f, -1100.42512f, -7.27868109f},
    {-271.815969f, 559.658047f, -32.4604748f},
    {1.96228996f, -57.1738145f, 308.723320f},
};
static const float k_y_from_lin[3] = {0.2126f, 0.7152f, 0.0722f};

/* Chroma of each palette; the error palette is fixed at hue 25 */
#define CHROMA_PRIMARY 36.f
#define CHROMA_SECONDARY 16.f
#define CHROMA_TERTIARY 24.f
#define CHROMA_NEUTRAL 6.f
#define CHROMA_NEUTRAL_VARIANT 8.f
#define HUE_ERROR 25.f
#define CHROMA_ERROR 84.f

/* x into [0, period) by subtraction; inputs stay within a few periods */
static float wrap(float x, float period)
{
    while (x >= period)
        x -= period;
    while (x < 0.f)
        x += period;
    return x;
}

/* sRGB channel 0..255 to linear 0..100 */
static float linearized(float c)
{
    float n = c / 255.f;
    return (n <= 0.040449936f ? n / 12.92f
                              : powf((n + 0.055f) / 1.055f, 2.4f)) *
           100.f;
}

/* linear 0..100 to sRGB 0..255, not rounded */
static float true_delinearized(float lin)
{
    float n = lin / 100.f;
    return (n <= 0.0031308f ? n * 12.92f
                            : 1.055f * powf(n, 1.f / 2.4f) - 0.055f) *
           255.f;
}

static int delinearized(float lin)
{
    float d = floorf(true_delinearized(lin) + 0.5f);
    /* NaN (a degenerate solve) fails both tests and lands on 0 */
    return d >= 255.f ? 255 : d >= 0.f ? (int) d : 0;
}

static uint32_t argb_of_lin(const float lin[3])
{
    return 0xFF000000u | ((uint32_t) delinearized(lin[0]) << 16) |
           ((uint32_t) delinearized(lin[1]) << 8) |
           (uint32_t) delinearized(lin[2]);
}

/* Y (0..100) of an L* */
static float y_of_lstar(float lstar)
{
    const float e = 216.f / 24389.f, kappa = 24389.f / 27.f;
    float ft = (lstar + 16.f) / 116.f, ft3 = ft * ft * ft;
    return 100.f * (ft3 > e ? ft3 : (116.f * ft - 16.f) / kappa);
}

static float sign_of(float x)
{
    return x < 0.f ? -1.f : x > 0.f ? 1.f : 0.f;
}

static float adapt(float cone)
{
    float af = powf(fabsf(cone), 0.42f);
    return sign_of(cone) * 400.f * af / (af + 27.13f);
}

static float unadapt(float adapted)
{
    float a = fabsf(adapted), base = 27.13f * a / (400.f - a);
    return sign_of(adapted) * powf(base > 0.f ? base : 0.f, 1.f / 0.42f);
}

/* CAM16 hue, in radians, of a linear sRGB color */
static float hue_of_lin(const float lin[3])
{
    float cone[3];
    for (int i = 0; i < 3; i++)
        cone[i] = adapt(lin[0] * k_scaled_from_lin[i][0] +
                        lin[1] * k_scaled_from_lin[i][1] +
                        lin[2] * k_scaled_from_lin[i][2]);
    return atan2f((cone[0] + cone[1] - 2.f * cone[2]) / 9.f,
                  (11.f * cone[0] - 12.f * cone[1] + cone[2]) / 11.f);
}

/* CAM16 hue of a seed in degrees. Gray (equal channels) has no hue, and the
 * reference's answer for it is rounding noise; it gets 0.
 */
static float seed_hue(uint32_t argb)
{
    float r = (float) ((argb >> 16) & 0xFF), g = (float) ((argb >> 8) & 0xFF),
          b = (float) (argb & 0xFF);
    if (r == g && g == b)
        return 0.f;
    float lin[3] = {linearized(r), linearized(g), linearized(b)};
    return wrap(hue_of_lin(lin) * (180.f / PI_F), 360.f);
}

/* Exact solution by Newton iteration on CAM16 J; 0 when the color is outside
 * the gamut or the iteration does not settle.
 */
static uint32_t solve_by_j(float hue_rad, float chroma, float y)
{
    float j = sqrtf(y) * 11.f;
    float e_hue = 0.25f * (cosf(hue_rad + 2.f) + 3.8f);
    float p1 = e_hue * (50000.f / 13.f) * VC_NC * VC_NBB;
    float h_sin = sinf(hue_rad), h_cos = cosf(hue_rad);

    for (int round = 0; round < 5; round++) {
        float jn = j / 100.f;
        float alpha = (chroma == 0.f || j == 0.f) ? 0.f : chroma / sqrtf(jn);
        float t = powf(alpha * VC_T_INNER, 1.f / 0.9f);
        float ac = VC_AW * powf(jn, 1.f / VC_C / VC_Z);
        float p2 = ac / VC_NBB;
        float gamma = 23.f * (p2 + 0.305f) * t /
                      (23.f * p1 + 11.f * t * h_cos + 108.f * t * h_sin);
        float a = gamma * h_cos, b = gamma * h_sin;
        float scaled[3] = {
            unadapt((460.f * p2 + 451.f * a + 288.f * b) / 1403.f),
            unadapt((460.f * p2 - 891.f * a - 261.f * b) / 1403.f),
            unadapt((460.f * p2 - 220.f * a - 6300.f * b) / 1403.f),
        };
        float lin[3];
        for (int i = 0; i < 3; i++)
            lin[i] = scaled[0] * k_lin_from_scaled[i][0] +
                     scaled[1] * k_lin_from_scaled[i][1] +
                     scaled[2] * k_lin_from_scaled[i][2];
        if (lin[0] < 0.f || lin[1] < 0.f || lin[2] < 0.f)
            return 0;
        float fnj = k_y_from_lin[0] * lin[0] + k_y_from_lin[1] * lin[1] +
                    k_y_from_lin[2] * lin[2];
        if (fnj <= 0.f)
            return 0;
        if (round == 4 || fabsf(fnj - y) < 0.002f) {
            if (lin[0] > 100.01f || lin[1] > 100.01f || lin[2] > 100.01f)
                return 0;
            return argb_of_lin(lin);
        }
        /* Newton step with 2 * f(j) / j standing in for f'(j) */
        j -= (fnj - y) * j / (2.f * fnj);
    }
    return 0;
}

/* Gamut fallback: the point of the gamut's cross-section at luminance y whose
 * hue is the target, found by bisecting along the polygon edge and then across
 * the 8-bit sRGB grid planes.
 */

static int in_range(float x)
{
    return x >= 0.f && x <= 100.f;
}

/* The nth of the 12 edges of the RGB cube, cut by the plane of luminance y;
 * v[0] < 0 when the edge misses it.
 */
static void nth_vertex(float y, int n, float v[3])
{
    const float kr = k_y_from_lin[0], kg = k_y_from_lin[1],
                kb = k_y_from_lin[2];
    float coord_a = n % 4 <= 1 ? 0.f : 100.f,
          coord_b = n % 2 == 0 ? 0.f : 100.f;
    float r, g, b;

    if (n < 4) {
        g = coord_a;
        b = coord_b;
        r = (y - g * kg - b * kb) / kr;
        if (in_range(r)) {
            v[0] = r, v[1] = g, v[2] = b;
            return;
        }
    } else if (n < 8) {
        b = coord_a;
        r = coord_b;
        g = (y - r * kr - b * kb) / kg;
        if (in_range(g)) {
            v[0] = r, v[1] = g, v[2] = b;
            return;
        }
    } else {
        r = coord_a;
        g = coord_b;
        b = (y - r * kr - g * kg) / kb;
        if (in_range(b)) {
            v[0] = r, v[1] = g, v[2] = b;
            return;
        }
    }
    v[0] = v[1] = v[2] = -1.f;
}

/* True when going counterclockwise from a, b comes before c. The bisection
 * keeps its target between the two ends, so a b a hair before a is rounding
 * noise, not almost a full turn.
 */
static int in_cyclic_order(float a, float b, float c)
{
    float ab = wrap(b - a + 8.f * PI_F, TWO_PI_F),
          ac = wrap(c - a + 8.f * PI_F, TWO_PI_F);
    if (ab > TWO_PI_F - 1e-4f)
        ab = 0.f;
    return ab < ac;
}

static void copy3(float dst[3], const float src[3])
{
    dst[0] = src[0], dst[1] = src[1], dst[2] = src[2];
}

static void bisect_to_segment(float y,
                              float target_hue,
                              float left[3],
                              float right[3])
{
    float mid[3], left_hue = 0.f, right_hue = 0.f;
    int initialized = 0, uncut = 1;

    left[0] = left[1] = left[2] = -1.f;
    copy3(right, left);
    for (int n = 0; n < 12; n++) {
        nth_vertex(y, n, mid);
        if (mid[0] < 0.f)
            continue;
        float mid_hue = hue_of_lin(mid);
        if (!initialized) {
            copy3(left, mid);
            copy3(right, mid);
            left_hue = right_hue = mid_hue;
            initialized = 1;
            continue;
        }
        if (uncut || in_cyclic_order(left_hue, mid_hue, right_hue)) {
            uncut = 0;
            if (in_cyclic_order(left_hue, target_hue, mid_hue)) {
                copy3(right, mid);
                right_hue = mid_hue;
            } else {
                copy3(left, mid);
                left_hue = mid_hue;
            }
        }
    }
}

/* Linear value (0..100) of the boundary between 8-bit channel values i and i +
 * 1
 */
static float critical_plane(int i)
{
    return linearized((float) i + 0.5f);
}

static void solve_by_bisect(float y, float target_hue, float out[3])
{
    float left[3], right[3];
    bisect_to_segment(y, target_hue, left, right);
    float left_hue = hue_of_lin(left);

    for (int axis = 0; axis < 3; axis++) {
        if (left[axis] == right[axis])
            continue;
        int l_plane, r_plane;
        if (left[axis] < right[axis]) {
            l_plane = (int) floorf(true_delinearized(left[axis]) - 0.5f);
            r_plane = (int) ceilf(true_delinearized(right[axis]) - 0.5f);
        } else {
            l_plane = (int) ceilf(true_delinearized(left[axis]) - 0.5f);
            r_plane = (int) floorf(true_delinearized(right[axis]) - 0.5f);
        }
        for (int i = 0; i < 8; i++) {
            if (r_plane - l_plane <= 1 && l_plane - r_plane <= 1)
                break;
            int m_plane = (int) floorf((float) (l_plane + r_plane) / 2.f);
            float coord = critical_plane(m_plane), mid[3];
            float t = (coord - left[axis]) / (right[axis] - left[axis]);
            for (int k = 0; k < 3; k++)
                mid[k] = left[k] + (right[k] - left[k]) * t;
            float mid_hue = hue_of_lin(mid);
            if (in_cyclic_order(left_hue, target_hue, mid_hue)) {
                copy3(right, mid);
                r_plane = m_plane;
            } else {
                copy3(left, mid);
                left_hue = mid_hue;
                l_plane = m_plane;
            }
        }
    }
    for (int k = 0; k < 3; k++)
        out[k] = (left[k] + right[k]) / 2.f;
}

/* The color of a palette at a tone */
static uint32_t tone_color(float hue, float chroma, int tone)
{
    float lstar = (float) tone, y = y_of_lstar(lstar);
    if (chroma < 0.0001f || lstar < 0.0001f || lstar > 99.9999f) {
        float gray[3] = {y, y, y};
        return argb_of_lin(gray);
    }
    float hue_rad = wrap(hue, 360.f) / 180.f * PI_F;
    uint32_t exact = solve_by_j(hue_rad, chroma, y);
    if (exact)
        return exact;
    float lin[3];
    solve_by_bisect(y, hue_rad, lin);
    return argb_of_lin(lin);
}

typedef struct {
    float hue, chroma;
} palette_t;

bool iui_theme_from_seed(uint32_t argb, bool dark, iui_theme_t *out)
{
    if (!out)
        return false;

    float hue = seed_hue(argb);
    const palette_t pri = {hue, CHROMA_PRIMARY}, sec = {hue, CHROMA_SECONDARY},
                    ter = {wrap(hue + 60.f, 360.f), CHROMA_TERTIARY},
                    neu = {hue, CHROMA_NEUTRAL},
                    nvr = {hue, CHROMA_NEUTRAL_VARIANT},
                    err = {HUE_ERROR, CHROMA_ERROR};

/* A role takes its light tone or its dark tone from one palette */
#define AT(p, light, dk) tone_color((p).hue, (p).chroma, dark ? (dk) : (light))

    out->primary = AT(pri, 40, 80);
    out->on_primary = AT(pri, 100, 20);
    out->primary_container = AT(pri, 90, 30);
    out->on_primary_container = AT(pri, 30, 90);

    out->secondary = AT(sec, 40, 80);
    out->on_secondary = AT(sec, 100, 20);
    out->secondary_container = AT(sec, 90, 30);
    out->on_secondary_container = AT(sec, 30, 90);

    out->tertiary = AT(ter, 40, 80);
    out->on_tertiary = AT(ter, 100, 20);
    out->tertiary_container = AT(ter, 90, 30);
    out->on_tertiary_container = AT(ter, 30, 90);

    out->surface = AT(neu, 98, 6);
    out->on_surface = AT(neu, 10, 90);
    out->surface_variant = AT(nvr, 90, 30);
    out->on_surface_variant = AT(nvr, 30, 80);
    out->surface_container_lowest = AT(neu, 100, 4);
    out->surface_container_low = AT(neu, 96, 10);
    out->surface_container = AT(neu, 94, 12);
    out->surface_container_high = AT(neu, 92, 17);
    out->surface_container_highest = AT(neu, 90, 22);

    out->outline = AT(nvr, 50, 60);
    out->outline_variant = AT(nvr, 80, 30);

    out->error = AT(err, 40, 80);
    out->on_error = AT(err, 100, 20);
    out->error_container = AT(err, 90, 30);
    out->on_error_container = AT(err, 30, 90);

    out->shadow = AT(neu, 0, 0);
    out->scrim = out->shadow;
    out->inverse_surface = AT(neu, 20, 90);
    out->inverse_on_surface = AT(neu, 95, 20);
    out->inverse_primary = AT(pri, 80, 40);
    out->focus_ring = 0; /* the MD3 focus ring */
#undef AT
    return true;
}

#endif /* CONFIG_FEATURE_DYNAMIC_COLOR */
