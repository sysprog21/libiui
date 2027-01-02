/*
 * Curve flattening
 *
 * The error of a flattened cubic Bezier is measured as the largest distance
 * between the polyline and the true curve in either direction (points of the
 * curve to the polyline segments, points of the segments to a very fine copy of
 * the curve), not the distance to the chord line. The set holds glyph-like
 * arcs, an S, a loop, control points that overshoot the end points, equal end
 * points, a straight and a point-sized curve, at 1x, 2x and 3x.
 *
 * The rule of iui_path_curve_to() is compared with the fixed rule it replaced
 * (0.15 segments per pixel of control polygon, 4 to 12) on segments and on the
 * pixels of a stroke that differ from a 200-segment reference by more than 0.1.
 * A candidate is measured next to them: the bound computed on each half of the
 * cubic after one de Casteljau split, each half cut into its own number of
 * equal steps. It must keep the tolerance; the table shows its segments, error
 * and time against the rule in use. Set IUI_FLATTEN_TABLE=1 to print the table;
 * docs/curve-flattening.md holds it.
 */

#include <stdlib.h>
#include <time.h>
#include "common.h"
#include "port-sw.h"

typedef struct {
    const char *name;
    double p[8]; /* x0 y0 x1 y1 x2 y2 x3 y3 at 1x */
} flat_curve_t;

static const flat_curve_t flat_curves[] = {
    {"arc", {0, 10, 0, 4.48, 4.48, 0, 10, 0}},
    {"s", {0, 0, 10, 0, 0, 10, 10, 10}},
    {"loop", {0, 0, 12, 12, -2, 12, 10, 0}},
    {"overshoot", {0, 0, 20, 0, 20, 0, 10, 0}},
    {"closed", {5, 5, 15, 0, -5, 0, 5, 5}},
    {"straight", {0, 0, 3, 3, 6, 6, 10, 10}},
    {"point", {4, 4, 4, 4, 4, 4, 4, 4}},
    {"tiny", {0, 0, 0.2, 0, 0.4, 0.1, 0.5, 0.1}},
    {"icon", {0, 0, 40, 0, 40, 40, 0, 40}},
};
#define FLAT_N ((int) (sizeof(flat_curves) / sizeof(flat_curves[0])))

/* The rule that was replaced */
static int flat_old_segments(const double *p, double s)
{
    /* The port counted on the scaled control points, in float */
    double len = fabs(p[2] - p[0]) + fabs(p[3] - p[1]) + fabs(p[4] - p[2]) +
                 fabs(p[5] - p[3]) + fabs(p[6] - p[4]) + fabs(p[7] - p[5]);
    double n = len * s * 0.15;
    n = n < 4.0 ? 4.0 : (n > 12.0 ? 12.0 : n);
    return (int) n;
}

/* Steps of each half of the cubic p0..p3 after a split at t = 1/2. The second
 * differences of the left half are a/4 and (a + b)/8, those of the right half
 * (a + b)/8 and b/4, with a = p0 - 2 p1 + p2 and b = p1 - 2 p2 + p3; each half
 * is cut into ceil(sqrt(0.75 * M / tolerance)) steps of its own parameter (at
 * least 1), so the polyline stays within the tolerance of each half.
 */
static void flat_half_counts(const float *q, int *nl, int *nr)
{
    float ax = q[0] - 2 * q[2] + q[4], ay = q[1] - 2 * q[3] + q[5];
    float bx = q[2] - 2 * q[4] + q[6], by = q[3] - 2 * q[5] + q[7];
    float a2 = ax * ax + ay * ay, b2 = bx * bx + by * by;
    float cx = ax + bx, cy = ay + by, c2 = (cx * cx + cy * cy) * 0.25f;
    float ml2 = (a2 > c2 ? a2 : c2) * (1.0f / 16.0f);
    float mr2 = (b2 > c2 ? b2 : c2) * (1.0f / 16.0f);
    float k = 0.75f / IUI_FLATTEN_TOLERANCE;
    float n[2] = {ceilf(sqrtf(k * sqrtf(ml2))), ceilf(sqrtf(k * sqrtf(mr2)))};
    int cap = IUI_FLATTEN_MAX_SEGMENTS / 2;
    for (int i = 0; i < 2; i++)
        n[i] = n[i] >= (float) cap ? (float) cap : (n[i] >= 1.0f ? n[i] : 1.0f);
    *nl = (int) n[0];
    *nr = (int) n[1];
}

static void flat_at(const double *p, double t, double *x, double *y)
{
    double mt = 1.0 - t;
    double a = mt * mt * mt, b = 3 * mt * mt * t, c = 3 * mt * t * t,
           d = t * t * t;
    *x = a * p[0] + b * p[2] + c * p[4] + d * p[6];
    *y = a * p[1] + b * p[3] + c * p[5] + d * p[7];
}

static double flat_seg_dist(double px,
                            double py,
                            double ax,
                            double ay,
                            double bx,
                            double by)
{
    double dx = bx - ax, dy = by - ay, l2 = dx * dx + dy * dy;
    double t = l2 > 0 ? ((px - ax) * dx + (py - ay) * dy) / l2 : 0;
    t = t < 0 ? 0 : (t > 1 ? 1 : t);
    double ex = px - (ax + t * dx), ey = py - (ay + t * dy);
    return sqrt(ex * ex + ey * ey);
}

#define FLAT_DENSE 1024
#define FLAT_PTS \
    (IUI_FLATTEN_MAX_SEGMENTS > 12 ? IUI_FLATTEN_MAX_SEGMENTS + 1 : 13)

/* Largest distance between the polyline xs/ys (n + 1 points) and the curve p */
static double flat_error(const double *p,
                         const double *xs,
                         const double *ys,
                         int n)
{
    static double cx[FLAT_DENSE + 1], cy[FLAT_DENSE + 1];
    for (int i = 0; i <= FLAT_DENSE; i++)
        flat_at(p, (double) i / FLAT_DENSE, &cx[i], &cy[i]);

    double worst = 0;
    for (int i = 0; i <= FLAT_DENSE; i++) { /* curve to polyline */
        double best = 1e30;
        for (int k = 0; k < n; k++) {
            double d =
                flat_seg_dist(cx[i], cy[i], xs[k], ys[k], xs[k + 1], ys[k + 1]);
            best = d < best ? d : best;
        }
        worst = best > worst ? best : worst;
    }
    for (int k = 0; k < n; k++) { /* polyline to curve */
        for (int j = 0; j <= 8; j++) {
            double x = xs[k] + (xs[k + 1] - xs[k]) * j / 8;
            double y = ys[k] + (ys[k + 1] - ys[k]) * j / 8;
            double best = 1e30;
            for (int i = 0; i < FLAT_DENSE; i++) {
                double d =
                    flat_seg_dist(x, y, cx[i], cy[i], cx[i + 1], cy[i + 1]);
                best = d < best ? d : best;
            }
            worst = best > worst ? best : worst;
        }
    }
    return worst;
}

/* The curve p scaled by @a s, cut into @a n equal parameter steps */
static void flat_poly(const double *p, double s, int n, double *xs, double *ys)
{
    double q[8];
    for (int i = 0; i < 8; i++)
        q[i] = p[i] * s;
    for (int i = 0; i <= n; i++)
        flat_at(q, (double) i / n, &xs[i], &ys[i]);
}

/* The curve p scaled by @a s, its halves cut into @a nl and @a nr steps */
static void flat_half_poly(const double *p,
                           double s,
                           int nl,
                           int nr,
                           double *xs,
                           double *ys)
{
    double q[8];
    for (int i = 0; i < 8; i++)
        q[i] = p[i] * s;
    for (int i = 0; i <= nl; i++)
        flat_at(q, 0.5 * i / nl, &xs[i], &ys[i]);
    for (int i = 1; i <= nr; i++)
        flat_at(q, 0.5 + 0.5 * i / nr, &xs[nl + i], &ys[nl + i]);
}

/* The control points of the curve scaled by @a s, as the port sees them */
static int flat_new_segments(const double *p, double s)
{
    return iui_path_curve_segments(
        (float) (p[0] * s), (float) (p[1] * s), (float) (p[2] * s),
        (float) (p[3] * s), (float) (p[4] * s), (float) (p[5] * s),
        (float) (p[6] * s), (float) (p[7] * s), IUI_PORT_MAX_PATH_POINTS);
}

static volatile float flat_sink;

#define FLAT_W 160
#define FLAT_H 160

static uint32_t fb[FLAT_W * FLAT_H];

/* Stroke the polyline of @a n steps (n + 1 points) into fb, 1 px wide */
static void flat_stroke_points(const double *xs, const double *ys, int n)
{
    static iui_path_state_t path;
    iui_raster_ctx_t r;
    iui_raster_setup(&r, fb, FLAT_W, FLAT_H, 0);
    iui_raster_clear(&r, 0xFF000000);
    iui_path_init(&path);
    for (int i = 0; i <= n; i++) {
        if (i == 0)
            iui_path_move_to(&path, (float) xs[i] + 8.0f, (float) ys[i] + 8.0f);
        else
            iui_path_line_to(&path, (float) xs[i] + 8.0f, (float) ys[i] + 8.0f);
    }
    iui_raster_path_stroke(&r, &path, 1.0f, 0xFFFFFFFF);
}

/* Pixels of the stroke of the polyline of @a n steps that differ from @a ref,
 * the stroke of 200 equal steps, by more than 0.1 (26 of 255) in a channel
 */
static int flat_pixel_diff(const double *xs,
                           const double *ys,
                           int n,
                           const uint32_t *ref)
{
    flat_stroke_points(xs, ys, n);
    int bad = 0;
    for (int i = 0; i < FLAT_W * FLAT_H; i++) {
        int d = 0;
        for (int sh = 0; sh < 24; sh += 8) {
            int x =
                (int) ((fb[i] >> sh) & 0xFF) - (int) ((ref[i] >> sh) & 0xFF);
            d = abs(x) > d ? abs(x) : d;
        }
        bad += d >= 26;
    }
    return bad;
}

enum { FLAT_OLD, FLAT_NEW, FLAT_HALVES, FLAT_RULES };

/* Nanoseconds to pick the segment count and evaluate the points, the same float
 * evaluation for every rule, for the table
 */
static double flat_cost_ns(const double *p, double s, int rule)
{
    float q[8], sink = 0.0f;
    enum { CALLS = 20000 };
    for (int i = 0; i < 8; i++)
        q[i] = (float) (p[i] * s);
    clock_t a = clock();
    for (int c = 0; c < CALLS; c++) {
        q[2] += 1e-6f; /* the count cannot be hoisted */
        int n, nr;
        if (rule == FLAT_OLD) {
            n = flat_old_segments(p, *(volatile const double *) &s);
        } else if (rule == FLAT_NEW) {
            n = iui_path_curve_segments(q[0], q[1], q[2], q[3], q[4], q[5],
                                        q[6], q[7], IUI_PORT_MAX_PATH_POINTS);
        } else {
            flat_half_counts(q, &n, &nr);
            n += nr;
        }
        for (int i = 1; i <= n; i++) {
            float t = (float) i / (float) n, mt = 1.0f - t;
            sink += mt * mt * mt * q[0] + 3 * mt * mt * t * q[2] +
                    3 * mt * t * t * q[4] + t * t * t * q[6] +
                    mt * mt * mt * q[1] + 3 * mt * mt * t * q[3] +
                    3 * mt * t * t * q[5] + t * t * t * q[7] + (float) c;
        }
    }
    flat_sink = sink;
    return (double) (clock() - a) * 1e9 / CLOCKS_PER_SEC / CALLS;
}

static int flat_cmp_double(const void *a, const void *b)
{
    double x = *(const double *) a, y = *(const double *) b;
    return (x > y) - (x < y);
}

/* Fewest equal parameter steps that keep the error within the tolerance */
static int flat_needed(const double *q)
{
    double xs[FLAT_PTS], ys[FLAT_PTS];
    for (int n = 1; n < IUI_FLATTEN_MAX_SEGMENTS; n++) {
        flat_poly(q, 1.0, n, xs, ys);
        if (flat_error(q, xs, ys, n) <= IUI_FLATTEN_TOLERANCE)
            return n;
    }
    return IUI_FLATTEN_MAX_SEGMENTS;
}

static void test_flatten_error_bound(void)
{
    TEST(flatten_error_bound);
    static uint32_t ref[FLAT_W * FLAT_H];
    bool table = getenv("IUI_FLATTEN_TABLE") != NULL;
    /* Per rule: segments, largest error and the time of every case */
    static const char *const rule_names[FLAT_RULES] = {"old", "current",
                                                       "halves"};
    int total[FLAT_RULES] = {0};
    double worst[FLAT_RULES] = {0}, ns[FLAT_RULES][FLAT_N * 3];
    int fewest_total = 0;
    if (table)
        printf(
            "\ncurve      scale   fewest |   old: n   err   px   ns |   new: n "
            "  err   px   ns | halves: n   err   px   ns\n");
    for (int c = 0; c < FLAT_N; c++) {
        for (int s = 1; s <= 3; s++) {
            const double *p = flat_curves[c].p;
            double xs[FLAT_PTS], ys[FLAT_PTS];
            int no = flat_old_segments(p, s), nn = flat_new_segments(p, s);
            ASSERT_TRUE(nn >= 1 && nn <= IUI_FLATTEN_MAX_SEGMENTS);

            /* The port function emits exactly these points */
            static iui_path_state_t path;
            iui_path_init(&path);
            iui_path_move_to(&path, (float) (p[0] * s), (float) (p[1] * s));
            iui_path_curve_to(&path, (float) (p[2] * s), (float) (p[3] * s),
                              (float) (p[4] * s), (float) (p[5] * s),
                              (float) (p[6] * s), (float) (p[7] * s));
            ASSERT_EQ(path.count, nn + 1);

            /* Error in the scaled space: the curve scaled by s */
            flat_poly(p, s, nn, xs, ys);
            double q[8];
            for (int i = 0; i < 8; i++)
                q[i] = p[i] * s;
            double err_new = flat_error(q, xs, ys, nn);
            /* Within the tolerance, and the port points are the polyline */
            ASSERT_TRUE(err_new <= IUI_FLATTEN_TOLERANCE + 0.01);
            for (int i = 0; i <= nn; i++) {
                ASSERT_TRUE(fabs((double) path.points_x[i] - xs[i]) < 0.01);
                ASSERT_TRUE(fabs((double) path.points_y[i] - ys[i]) < 0.01);
            }

            /* The candidate: each half of the split keeps the tolerance */
            float qf[8];
            for (int i = 0; i < 8; i++)
                qf[i] = (float) q[i];
            int nl, nr;
            flat_half_counts(qf, &nl, &nr);
            double hxs[FLAT_PTS], hys[FLAT_PTS];
            flat_half_poly(p, s, nl, nr, hxs, hys);
            double err_half = flat_error(q, hxs, hys, nl + nr);
            ASSERT_TRUE(err_half <= IUI_FLATTEN_TOLERANCE + 0.01);

            if (table) {
                int fewest = flat_needed(q), n[FLAT_RULES] = {no, nn, nl + nr};
                double rxs[FLAT_RULES][FLAT_PTS], rys[FLAT_RULES][FLAT_PTS];
                double err[FLAT_RULES] = {0, err_new, err_half};
                flat_poly(p, s, no, rxs[FLAT_OLD], rys[FLAT_OLD]);
                err[FLAT_OLD] = flat_error(q, rxs[FLAT_OLD], rys[FLAT_OLD], no);
                memcpy(rxs[FLAT_NEW], xs, sizeof(xs));
                memcpy(rys[FLAT_NEW], ys, sizeof(ys));
                memcpy(rxs[FLAT_HALVES], hxs, sizeof(hxs));
                memcpy(rys[FLAT_HALVES], hys, sizeof(hys));
                double ref_xs[201], ref_ys[201];
                flat_poly(p, s, 200, ref_xs, ref_ys);
                flat_stroke_points(ref_xs, ref_ys, 200);
                memcpy(ref, fb, sizeof(ref));
                int col = c * 3 + s - 1;
                fewest_total += fewest;
                printf("%-9s %3dx   %5d |", flat_curves[c].name, s, fewest);
                for (int r = 0; r < FLAT_RULES; r++) {
                    ns[r][col] = flat_cost_ns(p, s, r);
                    total[r] += n[r];
                    worst[r] = err[r] > worst[r] ? err[r] : worst[r];
                    printf(" %8d %5.3f %4d %4.0f |", n[r], err[r],
                           flat_pixel_diff(rxs[r], rys[r], n[r], ref),
                           ns[r][col]);
                }
                printf("\n");
            }
        }
    }
    if (table) {
        printf("\nover the %d cases   segments  largest error  median ns\n",
               FLAT_N * 3);
        printf("fewest              %8d\n", fewest_total);
        for (int r = 0; r < FLAT_RULES; r++) {
            qsort(ns[r], FLAT_N * 3, sizeof(double), flat_cmp_double);
            printf("%-18s  %8d  %13.3f  %9.0f\n", rule_names[r], total[r],
                   worst[r], ns[r][FLAT_N * 3 / 2]);
        }
    }
    PASS();
}

static void test_flatten_limits(void)
{
    TEST(flatten_limits);
    float nan = NAN, inf = INFINITY;
    ASSERT_EQ(iui_path_curve_segments(0, 0, nan, 0, 0, 0, 10, 0, 64), 1);
    ASSERT_EQ(iui_path_curve_segments(0, 0, inf, 0, 0, 0, 10, 0, 64),
              IUI_FLATTEN_MAX_SEGMENTS);
    ASSERT_EQ(iui_path_curve_segments(0, 0, 3, 0, 6, 0, 9, 0, 64), 1);
    /* A large curve is capped at the segment limit when the room allows more */
    ASSERT_EQ(iui_path_curve_segments(0, 0, 4000, 0, 4000, 4000, 0, 4000,
                                      IUI_FLATTEN_MAX_SEGMENTS + 100),
              IUI_FLATTEN_MAX_SEGMENTS);
    /* A large curve is capped by the room left, and never below 1 */
    ASSERT_EQ(iui_path_curve_segments(0, 0, 400, 0, 400, 400, 0, 400, 5), 5);
    ASSERT_EQ(iui_path_curve_segments(0, 0, 400, 0, 400, 400, 0, 400, 0), 1);
    PASS();
}

void run_flatten_tests(void)
{
    SECTION_BEGIN("Curve Flattening");
    test_flatten_error_bound();
    test_flatten_limits();
    SECTION_END();
}
