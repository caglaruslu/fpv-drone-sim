/* Procedural texture pack for the FPV simulator.
 *
 * Every texture is generated at start-up into a TEX_SIZE x TEX_SIZE RGBA8 buffer (no files).
 * The renderer multiplies the texture by the vertex colour (material tint * baked light), so the
 * textures are mostly neutral light greys; only glass, frames, rust and the like carry a colour.
 *
 * All textures tile seamlessly in both directions, except TEX_FOLIAGE (horizontally only).
 * Row 0 of the buffer is v = 0, which is the BOTTOM of a wall.
 */
#ifndef FPV_TEXTURES_H
#define FPV_TEXTURES_H

#define TEX_SIZE 256
enum { TEX_WHITE, TEX_GROUND, TEX_WALL, TEX_CONCRETE, TEX_CORR, TEX_CHECK, TEX_BRICK, TEX_WOOD, TEX_ROCK, TEX_ROOF,
       TEX_ASPHALT, TEX_PLASTER, TEX_HOUSE, TEX_METAL, TEX_TILE, TEX_SHOJI,
       TEX_FENCE, TEX_FOLIAGE, TEX_BARS, TEX_COUNT };
#define TEX_FIRST_CUTOUT TEX_FENCE                      /* ids >= this are alpha cut-outs */
extern const float TEX_METRES[TEX_COUNT][2];            /* intended world size of one repeat: metres across, metres up */
void tex_generate(int id, unsigned char *rgba);         /* fills TEX_SIZE*TEX_SIZE*4 bytes, row 0 = v 0 */

#endif
