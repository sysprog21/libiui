# Dynamic color

`iui_theme_from_seed(argb, dark, &theme)` builds a complete `iui_theme_t` from
one seed color, as Material You does. It exists only when the library is built
with `CONFIG_FEATURE_DYNAMIC_COLOR`, which is off by default; a library without
it contains none of this code and links without `powf` and `atan2f` from this
file.

```c
iui_theme_t theme;
if (iui_theme_from_seed(0xff3366cc, /* dark */ false, &theme))
    iui_set_theme(ctx, &theme);
```

**Never call it per frame.** One call runs about thirty color solves (Newton
iterations, `powf`, trigonometry, and for out-of-gamut tones a bisection). Call
it when the seed or the mode changes and keep the result. Nothing is cached and
nothing is allocated; the result is a pure function of the seed's RGB and the
mode (the seed's alpha is ignored, every output color is opaque).

The core uses no `double`: the solver is single-precision `float`, with the
precision measured below.

## Reference

| | |
|---|---|
| Implementation | [material-color-utilities](https://github.com/material-foundation/material-color-utilities), TypeScript port (`typescript/`) |
| Commit | `8423f34a2301508615a2e010e9f05c20bcc8d769` |
| Scheme | `SchemeTonalSpot`, spec version `2021` (the library default), platform `phone` |
| Contrast level | 0 |
| License | Apache-2.0 |

The commit is the one `scripts/gen-dynamic-ref.sh` refuses to run without. The
algorithm in `src/dynamic-color.c` is a port of that code (`hct_solver.ts`,
`cam16.ts`, `viewing_conditions.ts`, `color_spec_2021.ts`,
`tonal_palette.ts`) and is likewise Apache-2.0 derived work; the numeric
constants (the CAM16 matrices and the default viewing conditions) are the
reference's, printed from a run of it.

### Palettes

The seed gives its CAM16 hue `h` (degrees). A palette is a hue and a chroma; a
color of the palette is the sRGB color of that hue and chroma at a CIE L* tone
(0 to 100), or, where the chroma does not fit the sRGB gamut at that tone, the
in-gamut color of that hue with the greatest chroma.

| Palette | Hue | Chroma |
|---|---|---|
| primary | `h` | 36 |
| secondary | `h` | 16 |
| tertiary | `h + 60` | 24 |
| neutral | `h` | 6 |
| neutral variant | `h` | 8 |
| error | 25 | 84 |

### Roles

Tones are those of the reference at contrast level 0; they do not depend on the
seed (the reference was run on four seeds to confirm it). Each row is a field
of `iui_theme_t`, the reference role behind it, the palette and the tone in
light and dark mode.

| `iui_theme_t` field | Reference role | Palette | Light | Dark |
|---|---|---|---|---|
| `primary` | `primary` | primary | 40 | 80 |
| `on_primary` | `onPrimary` | primary | 100 | 20 |
| `primary_container` | `primaryContainer` | primary | 90 | 30 |
| `on_primary_container` | `onPrimaryContainer` | primary | 30 | 90 |
| `secondary` | `secondary` | secondary | 40 | 80 |
| `on_secondary` | `onSecondary` | secondary | 100 | 20 |
| `secondary_container` | `secondaryContainer` | secondary | 90 | 30 |
| `on_secondary_container` | `onSecondaryContainer` | secondary | 30 | 90 |
| `tertiary` | `tertiary` | tertiary | 40 | 80 |
| `on_tertiary` | `onTertiary` | tertiary | 100 | 20 |
| `tertiary_container` | `tertiaryContainer` | tertiary | 90 | 30 |
| `on_tertiary_container` | `onTertiaryContainer` | tertiary | 30 | 90 |
| `surface` | `surface` | neutral | 98 | 6 |
| `on_surface` | `onSurface` | neutral | 10 | 90 |
| `surface_variant` | `surfaceVariant` | neutral variant | 90 | 30 |
| `on_surface_variant` | `onSurfaceVariant` | neutral variant | 30 | 80 |
| `surface_container_lowest` | `surfaceContainerLowest` | neutral | 100 | 4 |
| `surface_container_low` | `surfaceContainerLow` | neutral | 96 | 10 |
| `surface_container` | `surfaceContainer` | neutral | 94 | 12 |
| `surface_container_high` | `surfaceContainerHigh` | neutral | 92 | 17 |
| `surface_container_highest` | `surfaceContainerHighest` | neutral | 90 | 22 |
| `outline` | `outline` | neutral variant | 50 | 60 |
| `outline_variant` | `outlineVariant` | neutral variant | 80 | 30 |
| `error` | `error` | error | 40 | 80 |
| `on_error` | `onError` | error | 100 | 20 |
| `error_container` | `errorContainer` | error | 90 | 30 |
| `on_error_container` | `onErrorContainer` | error | 30 | 90 |
| `shadow` | `shadow` | neutral | 0 | 0 |
| `scrim` | `scrim` | neutral | 0 | 0 |
| `inverse_surface` | `inverseSurface` | neutral | 20 | 90 |
| `inverse_on_surface` | `inverseOnSurface` | neutral | 95 | 20 |
| `inverse_primary` | `inversePrimary` | primary | 80 | 40 |

The reference roles `background`, `onBackground`, `surfaceDim`,
`surfaceBright`, `surfaceTint` and the fixed roles have no `iui_theme_t` field
and are not computed.

## Reference table and tolerance

`tests/md3-dynamic-ref.inc` holds the reference's themes for 20 seeds in both
modes (40 themes, 1280 colors). It is generated, not edited:

```sh
git clone https://github.com/material-foundation/material-color-utilities
git -C material-color-utilities checkout 8423f34a2301508615a2e010e9f05c20bcc8d769
scripts/gen-dynamic-ref.sh material-color-utilities
```

The script compiles the reference with `tsc` into a scratch directory and runs
`scripts/gen-dynamic-ref.mjs` on it; it needs `node` and `tsc`. The file
carries the reference's Apache-2.0 notice.

`tests/test-dynamic-color.c` (built with the feature on, as `make check` does)
requires every channel of every color to be within 1 of the table, and
requires `iui_theme_validate_contrast()` to report no failure for the table's
seeds and a sweep of 72 hues at three brightnesses, in both modes.

The 20 seeds cover the primaries and secondaries, a hue sweep, and seeds whose
tone-90 chroma does not fit the gamut (yellow, cyan, saturated blue).

Beyond the checked-in table, the port was compared with the reference during
development on 1.66 million colors (20000 random seeds and 6000 seeds along
saturated hue sweeps, both modes, all 32 roles) with the same tolerance:
every channel within 1, none beyond.

## Limits

- A gray seed (equal red, green and blue) has no hue. The reference's hue for
  it is rounding noise, so the port uses hue 0; it is not a reference case.
  Nearly gray seeds are defined, but their hue is sensitive to the seed's last
  bit.
- Float rounding can move a channel by 1 against the reference; no color
  beyond that was found.
- Only the TonalSpot scheme at contrast level 0 is implemented: no other
  variants (Vibrant, Expressive, Fidelity, ...), no contrast levels, no
  extraction of a seed from an image.
