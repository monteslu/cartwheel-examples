/* racer's procedural textures: every surface gets a full PBR set made here at load time (no
 * image files): albedo (sRGB), a tangent-space normal map from a height field, roughness and
 * ambient occlusion. Integer hashing and cartwheel/math.h only, so every host makes the same
 * texels. Sets are made once, on first use, and shared (tex_warm builds them a band of rows at a
 * time, for the loading screen). */
#ifndef RACER_TEXTURES_H
#define RACER_TEXTURES_H

#include <stdbool.h>

#include "three.h"

/* The road kinds are laid out for a road mesh: u runs across the road (0 left edge .. 1 right
 * edge, one repeat across) and v along it (one repeat per track_mesh_opts.tile_v metres), so
 * lane lines, edge lines and joints are painted into the texture at fixed u. The rest tile
 * freely (wall and ground kinds). */
enum {
  /* roads */
  TEX_ROAD_ASPHALT,   /* worn black top, white edge lines, dashed centre */
  TEX_ROAD_CONCRETE,  /* pale slabs with joints and cracks, faded paint */
  TEX_ROAD_DIRT,      /* packed earth with tyre ruts */
  TEX_ROAD_SALT,      /* cracked white salt crust, hex plates, faint tyre marks */
  TEX_ROAD_ICE,       /* blue-white ice, scratches and frost */
  TEX_ROAD_METAL,     /* diamond plate or grating with hazard edges */
  TEX_ROAD_WOOD,      /* planks along the road, nailed, weathered */
  TEX_ROAD_STONE,     /* temple flagstones, moss in the joints */
  TEX_ROAD_TECH,      /* dark panels with glowing lane strips (emissive via the albedo hint) */
  TEX_ROAD_SAND,      /* wind-rippled sand with wheel tracks */
  TEX_ROAD_WET,       /* asphalt, dark and glossy (low roughness), puddle patches */
  TEX_ROAD_GLASS,     /* a clear plate: faint grid, reflections do the rest */
  /* walls, barriers, structures: u runs UP the wall and v ALONG it, 4 m per repeat each, bottom at u = 0 */
  TEX_WALL_CONCRETE,  /* jersey-barrier concrete, stained */
  TEX_WALL_HAZARD,    /* diagonal yellow and black, scuffed */
  TEX_WALL_RUST,      /* corrugated, rusted sheet metal */
  TEX_WALL_BRICK,
  TEX_WALL_STONE,     /* big carved blocks */
  TEX_WALL_ICE,
  TEX_WALL_TECH,      /* sci-fi panels with rivets */
  TEX_WALL_WOOD,      /* planks, painted and chipped */
  /* ground and general */
  TEX_GROUND_SAND,
  TEX_GROUND_ROCK,
  TEX_GROUND_GRASS,
  TEX_GROUND_SNOW,
  TEX_GROUND_MUD,
  TEX_GROUND_ASH,
  TEX_METAL,          /* worn steel plate, rivets */
  TEX_RUST,           /* orange rust, streaks */
  TEX_PAINT_STRIPES,  /* kerb: red and white (the colours come from map_look) */
  TEX_ARROWS,         /* boost chevrons, alpha-ish: bright arrows on dark */
  TEX_NOISE,          /* soft grey noise: a generic detail map */
  TEX_TUNNEL,         /* tunnel lining: ribbed concrete rings, a lamp strip along the crown (u runs round the arch, 8 m per repeat) */
  TEX_GROUND_SALT,    /* the salt crust's plates and cracks with no road paint or tyre tracks (an arena floor), tiles freely */
  TEX_GROUND_STREAK,  /* weathered rock in long streaks, grey-olive and brown, dark seams: bare asteroid or cliff ground */
  TEX_WALL_FACADE,    /* a building's weathered wall, from a photo (terrain/roads/facade): tinted by the vertex colours */
  TEX_TRIM_HAZARD,    /* an arena trim's hazard stripes: ochre on dark slate, the hazard wall's stripes at a third of its contrast */
  TEX_KINDS
};

/* emit is NULL unless the kind glows (tech lanes, tunnel lamps, boost arrows): colour it with the material's emissive */
typedef struct tex_set { t3_texture *map, *normal, *rough, *ao, *emit; } tex_set;
const tex_set *tex_get(int kind);
/* Builds a band of kind's rows; true once the set is complete (loading screens call this a frame at a time). */
bool tex_warm(int kind);
float tex_warm_share(int kind); /* 0..1 of kind's set made so far (1: made) */
/* Dresses a physical material in a set. repeat_u / repeat_v multiply the mesh's uv. */
void tex_apply(t3_material *m, int kind, float repeat_u, float repeat_v, float normal_scale, float ao_intensity);
/* The kerb set for a pair of stripe colours (linear-free sRGB 0..1), built once per pair; the material colour stays white. */
const tex_set *tex_kerb(const float a[3], const float b[3]);
void tex_apply_kerb(t3_material *m, const float a[3], const float b[3], float repeat_u, float repeat_v, float normal_scale, float ao_intensity);
/* Slides a kind's maps (the boost arrows run forward by lowering dv). Moves the shared set: only for a kind one material owns. */
void tex_scroll(int kind, float du, float dv);
void tex_free_all(void);
void tex_forget(int kind); /* the next use of this kind makes its set again */
void tex_forget_kerbs(void); /* the next use of each kerb pair makes its set again */
extern int kerb_sat;        /* sw kerb_sat <0|1>: 1 = kerb stripes in full saturated red, as before (a gate's control) */
extern uint32_t tex_used[2];
extern uint32_t tex_hash; /* a checksum of everything made, a debug field */

/* a photographed material from the assets, read at (x, y) metres with one repeat every tile metres; false: no such file */
bool tex_photo_at(const char *path, float x, float y, float tile, float *r, float *g, float *b, float *height);

#endif
