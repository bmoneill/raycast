#ifndef RAYCAST_H
#define RAYCAST_H

#include <SDL3/SDL.h>
#include <stdint.h>

#ifdef __has_include
#if __has_include("raycast_version.h")
#include "raycast_version.h"
#endif
#endif
#ifndef RAYCAST_VERSION
#define RAYCAST_VERSION "unknown"
#endif

/**
 * @brief Raycast empty (transparent) color
 *
 * The alpha is 0, so no opaque color is equal to it, and the value is too large to be a texture ID.
 */
#define RAYCAST_EMPTY 0x00FFFFFE

/**
 * @brief Sprite collision radius in world units.
 *
 * This is the minimum distance a camera position may be from a collidable
 * sprite before raycast_collides_sprites() reports a hit.
 */
#define RAYCAST_SPRITE_COLLISION_RADIUS 0.3f

/**
 * @brief Wall collision radius in world units.
 *
 * This is the minimum distance raycast_move_camera_with_collision() keeps
 * between the camera and walls.  It is less than half a cell, so one-cell-wide
 * corridors stay passable.
 */
#define RAYCAST_WALL_COLLISION_RADIUS 0.2f

/**
 * @brief Raycast direction type
 */
typedef enum { RAYCAST_FORWARD, RAYCAST_BACKWARD, RAYCAST_LEFT, RAYCAST_RIGHT } RaycastDirection;

/**
 * @struct RaycastTexture
 * @brief Texture structure for wall rendering
 */
typedef struct {
    int* pixels; //!< ARGB pixel data
    int  width; //!< Width of the texture
    int  height; //!< Height of the texture
} RaycastTexture;

/**
 * @struct RaycastSprite
 * @brief A billboard sprite placed in world space.
 *
 * The texture pointer can be swapped freely at any time without affecting
 * the sprite's position or direction — use this to implement animations or
 * directional views (e.g. an enemy texture that changes when they turn
 * around).  Pixels with alpha == 0 in the texture are treated as
 * transparent and are not drawn.
 *
 * Ownership: sprites added via raycast_add_sprite() are owned and freed by
 * the Raycaster.  Sprite textures are NOT owned by the sprite; the caller
 * is responsible for their lifetime (e.g. by adding them to the raycaster's
 * texture array via raycast_add_texture() for automatic cleanup).
 */
typedef struct {
    float           x; //!< World-space X position
    float           y; //!< World-space Y position
    float           dirX; //!< Facing direction X (for movement and texture selection)
    float           dirY; //!< Facing direction Y
    RaycastTexture* texture; //!< Current display texture — swap freely, position unaffected
    int             collides; //!< Non-zero if this sprite blocks camera movement
} RaycastSprite;

/**
 * @struct RaycastHit
 * @brief Information about a raycast hit
 */
typedef struct {
    float distance; //!< Distance to the hit point (always positive), or 0 if no wall was hit
    float wallX; //!< Position where the wall was hit (0.0 to 1.0), from left to right as seen
    int   side; //!< Which side of the wall was hit (0 = vertical, 1 = horizontal)
    int   textureId; //!< ID of the texture to use (value of the map cell), or -1 if no wall was hit
    int   hit; //!< Non-zero if a wall was hit
} RaycastHit;

/**
 * @struct Raycaster
 * @brief Raycaster structure
 */
typedef struct {
    int*
        map; //!< 1D array representing the 2D map (ARGB color if untextured, texture ID if textured)
    int              width; //!< Width of the map
    int              height; //!< Height of the map
    RaycastTexture** textures; //!< Array of textures owned by this raycaster (NULL = removed)
    int              textureCount; //!< Length of the textures array, including removed entries
    int              textured; //!< Whether to use textures
    int* floorMap; //!< Per-cell floor texture IDs (RAYCAST_EMPTY = no texture / use background)
    int* ceilMap; //!< Per-cell ceiling texture IDs (RAYCAST_EMPTY = no texture / use background)
    RaycastSprite** sprites; //!< Array of sprites owned by this raycaster
    int             spriteCount; //!< Number of sprites
} Raycaster;

/**
 * @struct RaycastRect
 * @brief Raycast rectangle structure
 */
typedef struct {
    float x; //!< X coordinate
    float y; //!< Y coordinate
    float w; //!< Width
    float h; //!< Height
} RaycastRect;

/**
 * @struct RaycastCamera
 * @brief Raycast camera structure
 */
typedef struct {
    float posX; //!< X coordinate
    float posY; //!< Y coordinate
    float dirX; //!< Direction vector x
    float dirY; //!< Direction vector y
    float planeX; //!< Camera plane x (not used by rendering, which derives the plane from fov)
    float planeY; //!< Camera plane y (not used by rendering, which derives the plane from fov)
    int   fov; //!< Horizontal field of view in degrees (rendering limits it to 1-179)
} RaycastCamera;

#ifdef __cplusplus
extern "C" {
#endif

float raycast_cast(Raycaster* raycaster, float x, float y, float angle, int* hitColor);
void  raycast_cast_textured(Raycaster* raycaster, float x, float y, float angle, RaycastHit* hit);
RaycastTexture* raycast_texture_create(int width, int height);
RaycastTexture* raycast_texture_load_file(const char* path);
void            raycast_texture_destroy(RaycastTexture* texture);
int             raycast_add_texture(Raycaster* raycaster, RaycastTexture* texture);
int             raycast_remove_texture(Raycaster* raycaster, RaycastTexture* texture);
int raycast_add_floor(Raycaster* raycaster, RaycastTexture* texture, const RaycastRect* rect);
int raycast_add_ceiling(Raycaster* raycaster, RaycastTexture* texture, const RaycastRect* rect);
RaycastSprite* raycast_sprite_create(float x, float y, RaycastTexture* texture, int collides);
void           raycast_sprite_destroy(RaycastSprite* sprite);
int            raycast_add_sprite(Raycaster* raycaster, RaycastSprite* sprite);
int            raycast_remove_sprite(Raycaster* raycaster, RaycastSprite* sprite);
void           raycast_sprite_set_direction(RaycastSprite* sprite, float dirX, float dirY);
void           raycast_sprite_move(RaycastSprite* sprite, float speed);
void           raycast_sprite_set_texture(RaycastSprite* sprite, RaycastTexture* texture);
bool           raycast_collides(Raycaster* raycaster, float x, float y);
bool           raycast_collides_sprites(Raycaster* raycaster, float x, float y);
void           raycast_destroy(Raycaster* raycaster);
void           raycast_destroy_ptr(Raycaster* raycaster);
int            raycast_get_cell(Raycaster* raycaster, int x, int y);
int            raycast_set_cell(Raycaster* raycaster, int x, int y, int value);
void           raycast_set_textured(Raycaster* raycaster, int textured);
void           raycast_draw(Raycaster* raycaster, const RaycastRect* rect, const int* color);
void           raycast_erase(Raycaster* raycaster, const RaycastRect* rect);
Raycaster*     raycast_init(int w, int h);
int            raycast_init_ptr(Raycaster* raycaster, int w, int h);
void           raycast_move_camera(RaycastCamera* camera, RaycastDirection direction, float speed);
void           raycast_move_camera_with_collision(Raycaster*       raycaster,
                                                  RaycastCamera*   camera,
                                                  RaycastDirection direction,
                                                  float            speed);
void           raycast_render(Raycaster*           raycaster,
                              const RaycastCamera* camera,
                              SDL_Renderer*        renderer,
                              int                  w,
                              int                  h,
                              const int*           background);
void           raycast_render_textured(Raycaster*           raycaster,
                                       const RaycastCamera* camera,
                                       SDL_Renderer*        renderer,
                                       int                  w,
                                       int                  h,
                                       const int*           background);
void           raycast_render_2d(Raycaster*           raycaster,
                                 const RaycastCamera* camera,
                                 SDL_Renderer*        renderer,
                                 int                  w,
                                 float                scale,
                                 const int*           background,
                                 const int*           wallColor,
                                 const int*           rayColor);
void           raycast_rotate_camera(RaycastCamera* camera, float angle);
void           raycast_set_draw_color(SDL_Renderer* renderer, const int* color);
const char*    raycast_version(void);

#ifdef __cplusplus
}
#endif

#endif
