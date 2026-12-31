#include "raycast.h"

#include <math.h>
#include <stdbool.h>
#include <stdlib.h>

static int  get_or_add_texture(Raycaster* raycaster, RaycastTexture* texture);
static void render_sprites(Raycaster*           raycaster,
                           const RaycastCamera* camera,
                           uint32_t*            pixels,
                           int                  w,
                           int                  h,
                           float*               zBuffer);

/**
 * @brief Sort order entry used during sprite rendering.
 *
 * Sprites are rendered back-to-front so that closer sprites
 * paint over farther ones correctly.
 */
typedef struct {
    int   index; //!< Index into raycaster->sprites
    float dist; //!< Squared distance from camera (used for sort only)
} SpriteOrder;

static int compare_sprite_order(const void* a, const void* b) {
    float da = ((const SpriteOrder*) a)->dist;
    float db = ((const SpriteOrder*) b)->dist;
    return (da < db) ? 1 : (da > db) ? -1 : 0; /* descending: farthest first */
}

/**
 * @brief Smallest distance reported for a hit.
 *
 * Keeps a wall touching the starting point distinct from a miss.
 */
#define MIN_HIT_DISTANCE 0.0001f

/**
 * @brief Check whether a map cell value means that the cell is empty.
 *
 * Textured maps may also use -1, which is not a valid texture ID. In untextured maps -1 is
 * opaque white.
 *
 * @param raycaster The Raycaster instance containing the map.
 * @param cell The value of the map cell.
 * @return true if the cell is empty, false if it is a wall.
 */
static bool is_empty(const Raycaster* raycaster, int cell) {
    return cell == RAYCAST_EMPTY || (raycaster->textured && cell == -1);
}

/**
 * @brief Get the distance along a ray to where it leaves a cell on one axis.
 *
 * @param start The coordinate of the starting point on the axis.
 * @param rayDir The component of the direction vector on the axis.
 * @param cell The index of the cell on the axis.
 * @return The distance in multiples of the direction vector, or INFINITY if the ray does not move
 *         along the axis.
 */
static double next_boundary(float start, float rayDir, int cell) {
    if (rayDir == 0) {
        return INFINITY;
    }
    return ((double) cell + (rayDir > 0) - start) / rayDir;
}

/**
 * @brief Cast a ray along a direction vector using DDA.
 *
 * The distance is measured in multiples of the direction vector: the length of the ray for a unit
 * vector, or the perpendicular depth for a ray from column_ray().
 *
 * The cell containing the starting point is skipped, so a ray that starts inside a wall reports the
 * next one. A starting point on a cell boundary belongs to the cell that the ray enters, and that
 * cell is not skipped.
 *
 * @param raycaster The Raycaster instance containing the map.
 * @param x The x coordinate of the starting point.
 * @param y The y coordinate of the starting point.
 * @param rayDirX The x component of the direction vector.
 * @param rayDirY The y component of the direction vector.
 * @param hit Pointer to store the hit information. textureId receives the value of the map cell.
 */
static void cast_ray(
    const Raycaster* raycaster, float x, float y, float rayDirX, float rayDirY, RaycastHit* hit) {
    hit->distance  = 0.0f;
    hit->wallX     = 0.0f;
    hit->side      = 0;
    hit->textureId = -1;
    hit->hit       = 0;

    if (!(x >= 0 && x <= raycaster->width && y >= 0 && y <= raycaster->height)) {
        return;
    }

    int  mapX  = (int) x;
    int  mapY  = (int) y;
    int  stepX = (rayDirX < 0) ? -1 : 1;
    int  stepY = (rayDirY < 0) ? -1 : 1;

    bool edgeX = (x == mapX && rayDirX != 0);
    bool edgeY = (y == mapY && rayDirY != 0);
    if (edgeX && stepX < 0) {
        mapX--;
    }
    if (edgeY && stepY < 0) {
        mapY--;
    }

    // Perform DDA. Distances are doubles computed from the cell index, so that rounding errors do not
    // build up along the ray.
    double nextX    = next_boundary(x, rayDirX, mapX);
    double nextY    = next_boundary(y, rayDirY, mapY);
    int    side     = edgeX ? 0 : 1;
    double distance = 0.0;
    bool   skip     = !edgeX && !edgeY;
    while (mapX >= 0 && mapX < raycaster->width && mapY >= 0 && mapY < raycaster->height) {
        int cell = raycaster->map[mapY * raycaster->width + mapX];
        if (!skip && !is_empty(raycaster, cell)) {
            double wallX = (side == 0) ? y + distance * rayDirY : x + distance * rayDirX;
            wallX -= floor(wallX);
            // Keep textures unmirrored on the faces seen looking toward -x or +y
            if ((side == 0) ? rayDirX < 0 : rayDirY > 0) {
                wallX = 1.0 - wallX;
            }

            hit->distance  = (distance > MIN_HIT_DISTANCE) ? (float) distance : MIN_HIT_DISTANCE;
            hit->wallX     = (float) wallX;
            hit->side      = side;
            hit->textureId = cell;
            hit->hit       = 1;
            return;
        }

        skip = false;
        if (nextX < nextY) {
            distance = nextX;
            side     = 0;
            mapX += stepX;
            nextX = next_boundary(x, rayDirX, mapX);
        } else {
            distance = nextY;
            side     = 1;
            mapY += stepY;
            nextY = next_boundary(y, rayDirY, mapY);
        }
    }
}

/**
 * @brief Get the direction vector of an angle.
 *
 * Multiples of 90 degrees give exact vectors. cosf() and sinf() would leave a tiny component that
 * turns a ray running along a wall's edge into the wall.
 *
 * @param angle The angle in degrees.
 * @param dirX Pointer to store the x component.
 * @param dirY Pointer to store the y component.
 */
static void angle_direction(float angle, float* dirX, float* dirY) {
    float turn = fmodf(angle, 360.0f);
    if (turn == 0.0f) {
        *dirX = 1.0f;
        *dirY = 0.0f;
    } else if (turn == 90.0f || turn == -270.0f) {
        *dirX = 0.0f;
        *dirY = 1.0f;
    } else if (turn == 180.0f || turn == -180.0f) {
        *dirX = -1.0f;
        *dirY = 0.0f;
    } else if (turn == 270.0f || turn == -90.0f) {
        *dirX = 0.0f;
        *dirY = -1.0f;
    } else {
        float radians = angle * (M_PI / 180.0f);
        *dirX         = cosf(radians);
        *dirY         = sinf(radians);
    }
}

/**
 * @brief Cast a ray from a point at a given angle and return the distance to the first wall.
 *
 * This function performs DDA raycasting until the ray hits a cell that is not empty or leaves the
 * map. A starting point inside a wall reports that wall.
 *
 * @param raycaster The Raycaster instance containing the map.
 * @param x The x coordinate of the starting point.
 * @param y The y coordinate of the starting point.
 * @param angle The angle of the ray in degrees.
 * @param hitColor Pointer to store the map value of the wall. Not changed if no hit is found.
 *
 * @return The length of the ray up to the wall (always positive), or 0 if no hit is found.
 */
float raycast_cast(Raycaster* raycaster, float x, float y, float angle, int* hitColor) {
    if (x >= 0 && x < raycaster->width && y >= 0 && y < raycaster->height) {
        int cell = raycaster->map[(int) y * raycaster->width + (int) x];
        if (!is_empty(raycaster, cell)) {
            *hitColor = cell;
            return MIN_HIT_DISTANCE;
        }
    }

    RaycastHit hit;
    float      dirX;
    float      dirY;
    angle_direction(angle, &dirX, &dirY);
    cast_ray(raycaster, x, y, dirX, dirY, &hit);
    if (hit.hit) {
        *hitColor = hit.textureId;
    }
    return hit.distance;
}

/**
 * @brief Cast a ray with texture information.
 *
 * This function performs DDA raycasting to find wall intersections and returns
 * detailed hit information including texture coordinates. A starting point inside
 * a wall reports the next wall.
 *
 * @param raycaster The Raycaster instance containing the map.
 * @param x The x coordinate of the starting point.
 * @param y The y coordinate of the starting point.
 * @param angle The angle of the ray in degrees.
 * @param hit Pointer to store the hit information.
 */
void raycast_cast_textured(Raycaster* raycaster, float x, float y, float angle, RaycastHit* hit) {
    float dirX;
    float dirY;
    angle_direction(angle, &dirX, &dirY);
    cast_ray(raycaster, x, y, dirX, dirY, hit);
}

/**
 * @brief Check whether a 2D array of ints can be allocated and indexed with an int.
 *
 * @param width Width of the array.
 * @param height Height of the array.
 * @return true if both dimensions are positive and the size in bytes fits in an int.
 */
static bool is_valid_size(int width, int height) {
    return width > 0 && height > 0 && width <= INT32_MAX / (int) sizeof(int) / height;
}

/**
 * @brief Get the cells that a rectangle covers on one axis, clipped to the map.
 *
 * The first cell is the one containing @p start, and the number of cells is @p length rounded up.
 * The range is empty if the length is not positive or either value is NaN.
 *
 * @param start The coordinate where the rectangle starts. May be far outside the map.
 * @param length The size of the rectangle. May be infinite.
 * @param limit The size of the map.
 * @param first Pointer to store the first cell, from 0 to @p limit.
 * @param end Pointer to store the cell after the last one, from 0 to @p limit.
 */
static void clip_span(float start, float length, int limit, int* first, int* end) {
    double low  = floor((double) start);
    double high = low + ceil((double) length);
    *first      = !(low > 0) ? 0 : (low < limit) ? (int) low : limit;
    *end        = !(high > 0) ? 0 : (high < limit) ? (int) high : limit;
}

/**
 * @brief Set the value of every cell that a rectangle covers.
 *
 * @param raycaster The Raycaster instance that owns the cells.
 * @param cells The wall, floor or ceiling map of the raycaster.
 * @param rect The rectangle in map units.
 * @param value The value to store.
 */
static void fill_cells(const Raycaster* raycaster, int* cells, const RaycastRect* rect, int value) {
    int firstCol;
    int endCol;
    int firstRow;
    int endRow;
    clip_span(rect->x, rect->w, raycaster->width, &firstCol, &endCol);
    clip_span(rect->y, rect->h, raycaster->height, &firstRow, &endRow);
    for (int row = firstRow; row < endRow; row++) {
        for (int col = firstCol; col < endCol; col++) {
            cells[row * raycaster->width + col] = value;
        }
    }
}

/**
 * @brief Create a new texture.
 *
 * All pixels are initially transparent (0x00000000).
 *
 * @param width Width of the texture. Must be positive.
 * @param height Height of the texture. Must be positive.
 * @return The newly allocated texture, or NULL on failure or if the size is invalid.
 */
RaycastTexture* raycast_texture_create(int width, int height) {
    if (!is_valid_size(width, height)) {
        return NULL;
    }

    RaycastTexture* texture = (RaycastTexture*) malloc(sizeof(RaycastTexture));
    if (!texture) {
        return NULL;
    }

    texture->pixels = (int*) calloc((size_t) width * height, sizeof(int));
    if (!texture->pixels) {
        free(texture);
        return NULL;
    }

    texture->width  = width;
    texture->height = height;
    return texture;
}

/**
 * @brief Load a texture from a BMP file.
 *
 * Pixels are converted to ARGB.  Images without an alpha channel are opaque.
 *
 * @param path Path of the BMP file.
 * @return The newly allocated texture, or NULL on failure.
 */
RaycastTexture* raycast_texture_load_file(const char* path) {
    if (!path) {
        return NULL;
    }

    SDL_Surface* loaded = SDL_LoadBMP(path);
    if (!loaded) {
        return NULL;
    }
    SDL_Surface* surface = SDL_ConvertSurface(loaded, SDL_PIXELFORMAT_ARGB8888);
    SDL_DestroySurface(loaded);
    if (!surface) {
        return NULL;
    }

    RaycastTexture* texture = raycast_texture_create(surface->w, surface->h);
    if (texture) {
        for (int y = 0; y < surface->h; y++) {
            SDL_memcpy(texture->pixels + y * surface->w,
                       (const Uint8*) surface->pixels + (size_t) y * surface->pitch,
                       surface->w * sizeof(int));
        }
    }
    SDL_DestroySurface(surface);
    return texture;
}

/**
 * @brief Destroy a texture.
 *
 * A texture that has been added to a raycaster must be removed with
 * raycast_remove_texture() before it is destroyed.
 *
 * @param texture The texture to destroy.
 */
void raycast_texture_destroy(RaycastTexture* texture) {
    if (texture) {
        if (texture->pixels) {
            free(texture->pixels);
        }
        free(texture);
    }
}

/**
 * @brief Add a texture to the raycaster.
 *
 * The raycaster takes ownership of the texture: it will be freed by
 * raycast_destroy().  Adding a texture that has already been added has no
 * effect and returns its existing ID.
 *
 * @param raycaster The raycaster instance.
 * @param texture The texture to add.
 * @return The ID of the texture, or -1 on failure.  On failure the caller keeps ownership.
 */
int raycast_add_texture(Raycaster* raycaster, RaycastTexture* texture) {
    if (!raycaster || !texture) {
        return -1;
    }
    return get_or_add_texture(raycaster, texture);
}

/**
 * @brief Remove a texture from the raycaster.
 *
 * Ownership of the texture returns to the caller, who can free it with
 * raycast_texture_destroy().  Floor and ceiling cells that use the texture
 * become empty, as do wall cells if the raycaster is in textured mode, and
 * sprites that use the texture are hidden until they are given a new one.
 *
 * The IDs of other textures do not change.  The ID of the removed texture
 * may be reused by the next texture that is added.
 *
 * @param raycaster The raycaster instance.
 * @param texture The texture to remove.
 * @return 0 on success, 1 if the texture has not been added to the raycaster.
 */
int raycast_remove_texture(Raycaster* raycaster, RaycastTexture* texture) {
    if (!raycaster || !texture) {
        return 1;
    }

    int texId = 0;
    while (texId < raycaster->textureCount && raycaster->textures[texId] != texture) {
        texId++;
    }
    if (texId == raycaster->textureCount) {
        return 1;
    }
    raycaster->textures[texId] = NULL;

    for (int i = 0; i < raycaster->width * raycaster->height; i++) {
        if (raycaster->textured && raycaster->map[i] == texId) {
            raycaster->map[i] = RAYCAST_EMPTY;
        }
        if (raycaster->floorMap[i] == texId) {
            raycaster->floorMap[i] = RAYCAST_EMPTY;
        }
        if (raycaster->ceilMap[i] == texId) {
            raycaster->ceilMap[i] = RAYCAST_EMPTY;
        }
    }
    for (int i = 0; i < raycaster->spriteCount; i++) {
        if (raycaster->sprites[i]->texture == texture) {
            raycaster->sprites[i]->texture = NULL;
        }
    }
    return 0;
}

/**
 * @brief Fill a rectangular region of the floor map with a texture.
 *
 * Registers the texture with the raycaster if it has not been added yet
 * (equivalent to calling raycast_add_texture()), then stamps every cell
 * that @p rect covers, as raycast_draw() does, with that texture's ID.  Cells
 * outside the map bounds are silently ignored.
 *
 * The texture pointer itself is the only thing needed here — it can be
 * created programmatically with raycast_texture_create() or loaded from a
 * BMP file with raycast_texture_load_file().
 *
 * @param raycaster The raycaster instance.
 * @param texture   Texture to use for the floor in this region.
 * @param rect      Map-space rectangle to fill (x/y/w/h in tile units).
 * @return 0 on success, 1 on failure.
 */
int raycast_add_floor(Raycaster* raycaster, RaycastTexture* texture, const RaycastRect* rect) {
    if (!raycaster || !texture || !rect) {
        return 1;
    }
    int texId = get_or_add_texture(raycaster, texture);
    if (texId < 0) {
        return 1;
    }
    fill_cells(raycaster, raycaster->floorMap, rect, texId);
    return 0;
}

/**
 * @brief Fill a rectangular region of the ceiling map with a texture.
 *
 * Behaves identically to raycast_add_floor() but writes into the ceiling map.
 *
 * @param raycaster The raycaster instance.
 * @param texture   Texture to use for the ceiling in this region.
 * @param rect      Map-space rectangle to fill (x/y/w/h in tile units).
 * @return 0 on success, 1 on failure.
 */
int raycast_add_ceiling(Raycaster* raycaster, RaycastTexture* texture, const RaycastRect* rect) {
    if (!raycaster || !texture || !rect) {
        return 1;
    }
    int texId = get_or_add_texture(raycaster, texture);
    if (texId < 0) {
        return 1;
    }
    fill_cells(raycaster, raycaster->ceilMap, rect, texId);
    return 0;
}

/**
 * @brief Create a new sprite.
 *
 * @param x        Initial world-space X position.
 * @param y        Initial world-space Y position.
 * @param texture  Display texture.  May be NULL; can be changed later via
 *                 raycast_sprite_set_texture().  The sprite does NOT take
 *                 ownership of this pointer.
 * @param collides Non-zero if this sprite should block camera movement
 *                 (checked by raycast_collides_sprites()).
 * @return Newly allocated RaycastSprite, or NULL on allocation failure.
 */
RaycastSprite* raycast_sprite_create(float x, float y, RaycastTexture* texture, int collides) {
    RaycastSprite* sprite = (RaycastSprite*) calloc(1, sizeof(RaycastSprite));
    if (!sprite) {
        return NULL;
    }
    sprite->x        = x;
    sprite->y        = y;
    sprite->dirX     = 0.0f;
    sprite->dirY     = 0.0f;
    sprite->texture  = texture;
    sprite->collides = collides;
    return sprite;
}

/**
 * @brief Free a sprite.
 *
 * Only the sprite struct itself is freed.  The texture pointer is not
 * touched — manage texture lifetime separately (e.g. via
 * raycast_add_texture() / raycast_texture_destroy()).  A sprite that has been
 * added to a raycaster must be removed with raycast_remove_sprite() before it
 * is destroyed.
 *
 * @param sprite The sprite to free.
 */
void raycast_sprite_destroy(RaycastSprite* sprite) { free(sprite); }

/**
 * @brief Add a sprite to the raycaster.
 *
 * The raycaster takes ownership of the sprite: it will be freed by
 * raycast_destroy().  The sprite's texture is not affected.  Adding a sprite
 * that has already been added has no effect.
 *
 * @param raycaster The raycaster instance.
 * @param sprite    The sprite to add.
 * @return 0 on success, 1 on failure.  On failure the caller keeps ownership.
 */
int raycast_add_sprite(Raycaster* raycaster, RaycastSprite* sprite) {
    if (!raycaster || !sprite) {
        return 1;
    }
    for (int i = 0; i < raycaster->spriteCount; i++) {
        if (raycaster->sprites[i] == sprite) {
            return 0;
        }
    }
    RaycastSprite** newSprites
        = (RaycastSprite**) realloc(raycaster->sprites,
                                    (raycaster->spriteCount + 1) * sizeof(RaycastSprite*));
    if (!newSprites) {
        return 1;
    }
    raycaster->sprites                           = newSprites;
    raycaster->sprites[raycaster->spriteCount++] = sprite;
    return 0;
}

/**
 * @brief Remove a sprite from the raycaster.
 *
 * Ownership of the sprite returns to the caller, who can free it with
 * raycast_sprite_destroy().  The sprite's texture is not affected.
 *
 * @param raycaster The raycaster instance.
 * @param sprite    The sprite to remove.
 * @return 0 on success, 1 if the sprite has not been added to the raycaster.
 */
int raycast_remove_sprite(Raycaster* raycaster, RaycastSprite* sprite) {
    if (!raycaster || !sprite) {
        return 1;
    }
    for (int i = 0; i < raycaster->spriteCount; i++) {
        if (raycaster->sprites[i] == sprite) {
            raycaster->spriteCount--;
            for (int j = i; j < raycaster->spriteCount; j++) {
                raycaster->sprites[j] = raycaster->sprites[j + 1];
            }
            return 0;
        }
    }
    return 1;
}

/**
 * @brief Set the facing direction of a sprite.
 *
 * The direction vector does not need to be normalised.  It is used both
 * by raycast_sprite_move() (the sprite advances along this vector scaled
 * by speed) and by the caller for texture selection (e.g. choosing a
 * front vs. back texture based on dirX/dirY relative to the camera).
 *
 * @param sprite The sprite to update.
 * @param dirX   New X component of the direction vector.
 * @param dirY   New Y component of the direction vector.
 */
void raycast_sprite_set_direction(RaycastSprite* sprite, float dirX, float dirY) {
    if (!sprite) {
        return;
    }
    sprite->dirX = dirX;
    sprite->dirY = dirY;
}

/**
 * @brief Move a sprite along its current direction vector.
 *
 * Advances the sprite's world position by (dirX * speed, dirY * speed).
 * No collision checking is performed here — use raycast_collides() and
 * raycast_collides_sprites() before calling this if you need collision.
 *
 * @param sprite The sprite to move.
 * @param speed  Distance to move (world units).
 */
void raycast_sprite_move(RaycastSprite* sprite, float speed) {
    if (!sprite) {
        return;
    }
    sprite->x += sprite->dirX * speed;
    sprite->y += sprite->dirY * speed;
}

/**
 * @brief Replace a sprite's display texture without changing its position or direction.
 *
 * Use this to implement animations, directional sprites, or any other
 * per-frame texture swap.  The old texture pointer is simply overwritten;
 * neither the old nor the new texture is freed.
 *
 * @param sprite  The sprite to update.
 * @param texture The new display texture (may be NULL to hide the sprite).
 */
void raycast_sprite_set_texture(RaycastSprite* sprite, RaycastTexture* texture) {
    if (!sprite) {
        return;
    }
    sprite->texture = texture;
}

/**
 * @brief Return the distance from a point to the nearest collidable sprite.
 *
 * @param raycaster The raycaster instance.
 * @param x         World-space X of the point.
 * @param y         World-space Y of the point.
 * @return Distance to the nearest sprite position, or INFINITY if no sprite collides.
 */
static float sprite_distance(const Raycaster* raycaster, float x, float y) {
    float nearest = INFINITY;
    for (int i = 0; i < raycaster->spriteCount; i++) {
        const RaycastSprite* s = raycaster->sprites[i];
        if (!s || !s->collides) {
            continue;
        }
        float dx       = x - s->x;
        float dy       = y - s->y;
        float distance = sqrtf(dx * dx + dy * dy);
        if (distance < nearest) {
            nearest = distance;
        }
    }
    return nearest;
}

/**
 * @brief Check whether a world position is blocked by a collidable sprite.
 *
 * Returns true if the given point is within RAYCAST_SPRITE_COLLISION_RADIUS
 * world units of any sprite whose collides field is non-zero.
 *
 * @param raycaster The raycaster instance.
 * @param x         World-space X to test.
 * @param y         World-space Y to test.
 * @return true if the position collides with a sprite.
 */
bool raycast_collides_sprites(Raycaster* raycaster, float x, float y) {
    if (!raycaster) {
        return false;
    }
    return sprite_distance(raycaster, x, y) < RAYCAST_SPRITE_COLLISION_RADIUS;
}

/**
 * @brief Check if a point collides with an occupied pixel in the Raycaster map.
 *
 * This function checks if the given point is within the bounds of the Raycaster map and
 * if the corresponding pixel is not empty (i.e., it is occupied). Points outside the map
 * always collide.
 *
 * @param raycaster The Raycaster instance containing the map.
 * @param x The x coordinate to check for collision.
 * @param y The y coordinate to check for collision.
 * @return true if the point collides with an occupied pixel, false otherwise.
 */
bool raycast_collides(Raycaster* raycaster, float x, float y) {
    if (!raycaster) {
        return false;
    }
    if (!(x >= 0 && x < raycaster->width && y >= 0 && y < raycaster->height)) {
        return true;
    }
    int mapX = (int) x;
    int mapY = (int) y;
    if (!is_empty(raycaster, raycaster->map[mapY * raycaster->width + mapX])) {
        return true;
    }
    return false;
}

/**
 * @brief Free everything a Raycaster owns, but not the Raycaster itself.
 *
 * @param raycaster The Raycaster instance to clean up.
 */
static void free_contents(Raycaster* raycaster) {
    free(raycaster->map);
    free(raycaster->floorMap);
    free(raycaster->ceilMap);
    for (int i = 0; i < raycaster->textureCount; i++) {
        raycast_texture_destroy(raycaster->textures[i]);
    }
    free(raycaster->textures);
    for (int i = 0; i < raycaster->spriteCount; i++) {
        raycast_sprite_destroy(raycaster->sprites[i]);
    }
    free(raycaster->sprites);
}

/**
 * @brief Destroy a Raycaster instance.
 *
 * This function frees the Raycaster instance, its maps, and all textures and sprites that
 * have been added to it. The instance must have been allocated by raycast_init() or malloc().
 * Use raycast_destroy_ptr() for an instance that is on the stack or part of another struct.
 *
 * @param raycaster The Raycaster instance to destroy.
 */
void raycast_destroy(Raycaster* raycaster) {
    if (raycaster) {
        free_contents(raycaster);
        free(raycaster);
    }
}

/**
 * @brief Free everything a Raycaster instance owns, but not the instance itself.
 *
 * This function frees the maps, textures and sprites of an instance that was initialized with
 * raycast_init_ptr(). The instance is zeroed, so it can be initialized again.
 *
 * @param raycaster The Raycaster instance to clean up.
 */
void raycast_destroy_ptr(Raycaster* raycaster) {
    if (raycaster) {
        free_contents(raycaster);
        *raycaster = (Raycaster){ 0 };
    }
}

/**
 * @brief Get the value of a map cell.
 *
 * @param raycaster The Raycaster instance to read from.
 * @param x The x coordinate of the cell.
 * @param y The y coordinate of the cell.
 * @return The ARGB color of the cell (texture ID in textured mode), or RAYCAST_EMPTY if the cell
 *         is empty or outside the map.
 */
int raycast_get_cell(Raycaster* raycaster, int x, int y) {
    if (!raycaster || x < 0 || x >= raycaster->width || y < 0 || y >= raycaster->height) {
        return RAYCAST_EMPTY;
    }
    return raycaster->map[y * raycaster->width + x];
}

/**
 * @brief Set the value of a map cell.
 *
 * @param raycaster The Raycaster instance to modify.
 * @param x The x coordinate of the cell.
 * @param y The y coordinate of the cell.
 * @param value The ARGB color of the cell (texture ID in textured mode), or RAYCAST_EMPTY.
 * @return 0 on success, 1 if the cell is outside the map.
 */
int raycast_set_cell(Raycaster* raycaster, int x, int y, int value) {
    if (!raycaster || x < 0 || x >= raycaster->width || y < 0 || y >= raycaster->height) {
        return 1;
    }
    raycaster->map[y * raycaster->width + x] = value;
    return 0;
}

/**
 * @brief Set whether map cells hold texture IDs or colors.
 *
 * Existing map cells are not converted.
 *
 * @param raycaster The Raycaster instance to modify.
 * @param textured Non-zero if map cells hold texture IDs, 0 if they hold ARGB colors.
 */
void raycast_set_textured(Raycaster* raycaster, int textured) {
    if (raycaster) {
        raycaster->textured = textured;
    }
}

/**
 * @brief Draw a rectangle on the Raycaster map.
 *
 * This function fills a rectangle area on the Raycaster map with the specified color.
 * The rectangle starts at the cell containing its top-left point and covers its width and height
 * rounded up to whole cells. It is clipped to the bounds of the map.
 *
 * @param raycaster The Raycaster instance to draw on.
 * @param rect The rectangle to draw, defined by its top-left point and size.
 * @param color The color (texture ID in textured mode) to fill the rectangle with.
 */
void raycast_draw(Raycaster* raycaster, const RaycastRect* rect, const int* color) {
    if (!raycaster || !rect || !color) {
        return;
    }
    fill_cells(raycaster, raycaster->map, rect, *color);
}

/**
 * @brief Erase a rectangle area on the Raycaster map.
 *
 * This function sets a rectangle area to be empty.
 *
 * @param raycaster The Raycaster instance to erase from.
 * @param rect The rectangle area to erase, defined by its top-left point and size.
 */
void raycast_erase(Raycaster* raycaster, const RaycastRect* rect) {
    int empty = RAYCAST_EMPTY;
    raycast_draw(raycaster, rect, &empty);
}

/**
 * @brief Initialize a Raycaster instance.
 *
 * This function allocates a new Raycaster instance and initializes it with the specified width and height.
 * All wall, floor and ceiling cells are initially empty.
 *
 * @param w The width of the Raycaster map. Must be positive.
 * @param h The height of the Raycaster map. Must be positive.
 * @return The newly allocated Raycaster instance, or NULL on failure or if the size is invalid.
 */
Raycaster* raycast_init(int w, int h) {
    Raycaster* raycaster = (Raycaster*) calloc(1, sizeof(Raycaster));
    if (!raycaster) {
        return NULL;
    }

    int result = raycast_init_ptr(raycaster, w, h);

    if (result) {
        free(raycaster);
        return NULL;
    }

    return raycaster;
}

/**
 * @brief (Re-)Initialize an allocated raycaster instance.
 *
 * This function initializes or re-initializes a pre-allocated Raycaster instance with the specified width and height.
 * All wall, floor and ceiling cells are initially empty.
 *
 * The instance must be zeroed (e.g. allocated with calloc()) before it is initialized for the first time.
 * When an instance is re-initialized, its maps and all textures and sprites that have been added to it are freed.
 * On failure the instance is left unchanged.
 *
 * Free the instance with raycast_destroy(), or with raycast_destroy_ptr() if it was not allocated with malloc()
 * or calloc().
 *
 * @param raycaster The Raycaster to initialize.
 * @param w The width of the Raycaster map. Must be positive.
 * @param h The height of the Raycaster map. Must be positive.
 * @return 0 on success, 1 on memory allocation failure or if an argument is invalid.
 */
int raycast_init_ptr(Raycaster* raycaster, int w, int h) {
    if (!raycaster || !is_valid_size(w, h)) {
        return 1;
    }

    size_t size     = (size_t) w * h * sizeof(int);
    int*   map      = (int*) malloc(size);
    int*   floorMap = (int*) malloc(size);
    int*   ceilMap  = (int*) malloc(size);
    if (!map || !floorMap || !ceilMap) {
        free(map);
        free(floorMap);
        free(ceilMap);
        return 1;
    }

    for (int i = 0; i < w * h; i++) {
        map[i]      = RAYCAST_EMPTY;
        floorMap[i] = RAYCAST_EMPTY;
        ceilMap[i]  = RAYCAST_EMPTY;
    }

    free_contents(raycaster);
    raycaster->map          = map;
    raycaster->floorMap     = floorMap;
    raycaster->ceilMap      = ceilMap;
    raycaster->width        = w;
    raycaster->height       = h;
    raycaster->textures     = NULL;
    raycaster->textureCount = 0;
    raycaster->textured     = 0;
    raycaster->sprites      = NULL;
    raycaster->spriteCount  = 0;
    return 0;
}

/**
 * @brief Move the camera in the specified direction.
 *
 * No collision checking is performed here. Use raycast_move_camera_with_collision() to stop at
 * walls and sprites.
 *
 * @param camera The camera to move.
 * @param direction The direction to move the camera.
 * @param speed The distance to move, as a multiple of the length of the camera's direction vector.
 *              Negative values move the opposite way.
 */
void raycast_move_camera(RaycastCamera* camera, RaycastDirection direction, float speed) {
    if (!camera) {
        return;
    }
    if (direction == RAYCAST_FORWARD) {
        camera->posX += camera->dirX * speed;
        camera->posY += camera->dirY * speed;
    } else if (direction == RAYCAST_BACKWARD) {
        camera->posX -= camera->dirX * speed;
        camera->posY -= camera->dirY * speed;
    } else if (direction == RAYCAST_LEFT) {
        camera->posX += camera->dirY * speed;
        camera->posY -= camera->dirX * speed;
    } else if (direction == RAYCAST_RIGHT) {
        camera->posX -= camera->dirY * speed;
        camera->posY += camera->dirX * speed;
    }
}

/**
 * @brief Longest step in world units when moving the camera with collision.
 */
#define CAMERA_MAX_STEP (RAYCAST_WALL_COLLISION_RADIUS / 2.0f)

/**
 * @brief Return the distance from a point to the nearest wall.
 *
 * Only the cell containing the point and its eight neighbors are checked, which
 * covers every wall less than one unit away. Cells outside the map count as walls.
 *
 * @param raycaster The Raycaster instance containing the map.
 * @param x The x coordinate of the point.
 * @param y The y coordinate of the point.
 * @return The distance to the nearest wall, 0 inside a wall, or INFINITY if no wall is near.
 */
static float wall_distance(Raycaster* raycaster, float x, float y) {
    float nearest = INFINITY;
    for (int j = -1; j <= 1; j++) {
        for (int i = -1; i <= 1; i++) {
            float cellX = floorf(x) + i;
            float cellY = floorf(y) + j;
            if (!raycast_collides(raycaster, cellX, cellY)) {
                continue;
            }
            float dx       = fmaxf(fmaxf(cellX - x, x - (cellX + 1)), 0.0f);
            float dy       = fmaxf(fmaxf(cellY - y, y - (cellY + 1)), 0.0f);
            float distance = sqrtf(dx * dx + dy * dy);
            if (distance < nearest) {
                nearest = distance;
            }
        }
    }
    return nearest;
}

/**
 * @brief Check whether a point is surrounded by walls.
 *
 * A point on the edge of a wall that also touches an empty cell is not.
 *
 * @param raycaster The Raycaster instance containing the map.
 * @param x The x coordinate of the point.
 * @param y The y coordinate of the point.
 * @return true if every cell that touches the point is a wall or outside the map.
 */
static bool is_inside_wall(Raycaster* raycaster, float x, float y) {
    // A point on a cell boundary also touches the cell before it
    int firstI = (x == floorf(x)) ? -1 : 0;
    int firstJ = (y == floorf(y)) ? -1 : 0;
    for (int j = firstJ; j <= 0; j++) {
        for (int i = firstI; i <= 0; i++) {
            if (!raycast_collides(raycaster, floorf(x) + i, floorf(y) + j)) {
                return false;
            }
        }
    }
    return true;
}

/**
 * @brief Move the camera by a small offset unless a wall or sprite is in the way.
 *
 * An offset is rejected if it ends within the collision radius of a wall or sprite and
 * closer to it than before, so a camera that is already within the radius can move away.
 * A camera that is not inside a wall cannot move into one, even from the wall's edge.
 *
 * @param raycaster The Raycaster instance containing the map and sprites.
 * @param camera The camera to move.
 * @param dx The x offset.
 * @param dy The y offset.
 * @return true if the camera was moved, false if the offset was rejected.
 */
static bool step_camera(Raycaster* raycaster, RaycastCamera* camera, float dx, float dy) {
    float x    = camera->posX + dx;
    float y    = camera->posY + dy;
    float wall = wall_distance(raycaster, x, y);
    if (wall < RAYCAST_WALL_COLLISION_RADIUS
        && wall < wall_distance(raycaster, camera->posX, camera->posY)) {
        return false;
    }
    // The distance is 0 both on a wall's edge and inside it, so the check above allows this
    if (is_inside_wall(raycaster, x, y) && !is_inside_wall(raycaster, camera->posX, camera->posY)) {
        return false;
    }
    if (raycast_collides_sprites(raycaster, x, y)
        && sprite_distance(raycaster, x, y)
               < sprite_distance(raycaster, camera->posX, camera->posY)) {
        return false;
    }
    camera->posX = x;
    camera->posY = y;
    return true;
}

/**
 * @brief Move the camera in the specified direction, stopping at walls and collidable sprites.
 *
 * The camera is kept RAYCAST_WALL_COLLISION_RADIUS away from walls and the edge of the map, and
 * RAYCAST_SPRITE_COLLISION_RADIUS away from sprites whose collides field is non-zero. The move is
 * made in short steps, so nothing on the way is skipped. When a step is blocked, the camera slides
 * along the x or y axis if it can.
 *
 * A camera that starts within either radius can move away, and one that starts inside a wall can
 * move out of it. A move longer than the map's width plus height is shortened to that length, and
 * a move that is not finite is ignored.
 *
 * @param raycaster The Raycaster instance containing the map and sprites.
 * @param camera The camera to move.
 * @param direction The direction to move the camera.
 * @param speed The distance to move, as a multiple of the length of the camera's direction vector.
 *              Negative values move the opposite way.
 */
void raycast_move_camera_with_collision(Raycaster*       raycaster,
                                        RaycastCamera*   camera,
                                        RaycastDirection direction,
                                        float            speed) {
    if (!raycaster || !camera) {
        return;
    }

    // Move a copy of the camera from the origin to get the offset
    RaycastCamera offset = *camera;
    offset.posX          = 0.0f;
    offset.posY          = 0.0f;
    raycast_move_camera(&offset, direction, speed);

    float distance = hypotf(offset.posX, offset.posY);
    if (!isfinite(distance) || distance == 0.0f) {
        return;
    }

    float   length = fminf(distance, (float) raycaster->width + (float) raycaster->height);
    int64_t steps  = (int64_t) ceilf(length / CAMERA_MAX_STEP);
    float   dx     = offset.posX / distance * length / steps;
    float   dy     = offset.posY / distance * length / steps;
    for (int64_t i = 0; i < steps; i++) {
        if (!step_camera(raycaster, camera, dx, dy) && !step_camera(raycaster, camera, dx, 0.0f)
            && !step_camera(raycaster, camera, 0.0f, dy)) {
            break;
        }
    }
}

/**
 * @brief Unit direction and matching projection plane of a camera.
 */
typedef struct {
    float dirX; //!< Direction x (unit length)
    float dirY; //!< Direction y (unit length)
    float planeX; //!< Projection plane x (length tan(fov / 2))
    float planeY; //!< Projection plane y (length tan(fov / 2))
} CameraBasis;

/**
 * @brief Get the unit direction and projection plane of a camera.
 *
 * The plane is derived from the direction and fov, so camera->planeX and camera->planeY are not
 * read. The direction may have any length; a zero vector is treated as (1, 0). The field of view is
 * limited to 1-179 degrees.
 *
 * @param camera The camera to read.
 * @return The basis shared by walls, floors, ceilings, sprites and minimap rays.
 */
static CameraBasis get_camera_basis(const RaycastCamera* camera) {
    CameraBasis basis  = { 1.0f, 0.0f, 0.0f, 0.0f };
    float       length = hypotf(camera->dirX, camera->dirY);
    if (length > 0.0f) {
        basis.dirX = camera->dirX / length;
        basis.dirY = camera->dirY / length;
    }

    float planeLength = tanf(SDL_clamp(camera->fov, 1, 179) * (M_PI / 360.0f));
    basis.planeX      = -basis.dirY * planeLength;
    basis.planeY      = basis.dirX * planeLength;
    return basis;
}

/**
 * @brief Get the ray through the center of a screen column.
 *
 * @param basis The camera basis.
 * @param x The screen column.
 * @param w The number of screen columns.
 * @param rayDirX Pointer to store the x component of the ray.
 * @param rayDirY Pointer to store the y component of the ray.
 */
static void column_ray(const CameraBasis* basis, int x, int w, float* rayDirX, float* rayDirY) {
    float cameraX = 2.0f * (x + 0.5f) / w - 1.0f;
    *rayDirX      = basis->dirX + basis->planeX * cameraX;
    *rayDirY      = basis->dirY + basis->planeY * cameraX;
}

/**
 * @brief Get the first pixel whose center is at or after an edge, limited to the screen.
 *
 * @param edge The position of the edge in pixels. May be far outside the screen.
 * @param limit The size of the screen in pixels.
 * @return The pixel, from 0 to @p limit.
 */
static int edge_to_pixel(float edge, int limit) {
    float pixel = ceilf(edge - 0.5f);
    if (!(pixel > 0.0f)) {
        return 0;
    }
    return (pixel < limit) ? (int) pixel : limit;
}

/**
 * @brief Look up a texture by ID.
 *
 * @param raycaster The Raycaster instance.
 * @param id The texture ID.
 * @return The texture, or NULL if there is no texture with this ID.
 */
static const RaycastTexture* find_texture(const Raycaster* raycaster, int id) {
    return (id >= 0 && id < raycaster->textureCount) ? raycaster->textures[id] : NULL;
}

/**
 * @brief Get the texture pixel at a position given as fractions of the texture size.
 *
 * @param texture The texture to sample.
 * @param u The horizontal position (0.0 to 1.0).
 * @param v The vertical position (0.0 to 1.0).
 * @return The ARGB color of the pixel.
 */
static uint32_t sample_texture(const RaycastTexture* texture, float u, float v) {
    int texX = (int) (u * texture->width);
    int texY = (int) (v * texture->height);
    texX     = SDL_clamp(texX, 0, texture->width - 1);
    texY     = SDL_clamp(texY, 0, texture->height - 1);
    return (uint32_t) texture->pixels[texY * texture->width + texX];
}

/**
 * @brief Render the Raycaster map to the display.
 *
 * Nothing is drawn if a pointer is NULL or the size is not positive.
 *
 * @param raycaster The Raycaster instance to render.
 * @param camera The camera settings for rendering.
 * @param renderer The SDL_Renderer to use for rendering.
 * @param w The width of the rendering area.
 * @param h The height of the rendering area.
 * @param background The background color to use for empty spaces.
 */
void raycast_render(Raycaster*           raycaster,
                    const RaycastCamera* camera,
                    SDL_Renderer*        renderer,
                    int                  w,
                    int                  h,
                    const int*           background) {
    if (!raycaster || !camera || !renderer || !background || w <= 0 || h <= 0) {
        return;
    }

    CameraBasis basis = get_camera_basis(camera);
    SDL_FRect   area  = { 0.0f, 0.0f, (float) w, (float) h };
    raycast_set_draw_color(renderer, background);
    SDL_RenderFillRect(renderer, &area);

    // Render each vertical slice (column) of the screen
    for (int x = 0; x < w; x++) {
        float      rayDirX;
        float      rayDirY;
        RaycastHit hit;
        column_ray(&basis, x, w, &rayDirX, &rayDirY);
        cast_ray(raycaster, camera->posX, camera->posY, rayDirX, rayDirY, &hit);
        if (!hit.hit) {
            continue;
        }

        // Simple wall height calculation (inverse proportional to distance)
        float wallHeight = h / hit.distance;
        int   wallTop    = edge_to_pixel((h - wallHeight) / 2.0f, h);
        int   wallBottom = edge_to_pixel((h + wallHeight) / 2.0f, h);
        if (wallTop < wallBottom) {
            raycast_set_draw_color(renderer, &hit.textureId);
            SDL_RenderLine(renderer, x, wallTop, x, wallBottom - 1);
        }
    }
}

/**
 * @brief Render textured floors and ceilings as a full-screen pre-pass.
 *
 * Uses perspective-correct floor casting to project each screen row back into
 * world space, samples the per-cell floor/ceiling texture at that position,
 * and falls back to @p background for cells that have no texture assigned.
 *
 * This function is called internally by raycast_render_textured() before the
 * wall rendering loop so that walls are composited on top.
 *
 * @param raycaster The Raycaster instance.
 * @param camera    The active camera.
 * @param pixels    ARGB pixel buffer to draw into (w * h pixels).
 * @param w         Render width in pixels.
 * @param h         Render height in pixels.
 * @param background Fallback ARGB color for cells with no floor/ceiling texture.
 */
static void render_floor_ceiling(Raycaster*           raycaster,
                                 const RaycastCamera* camera,
                                 uint32_t*            pixels,
                                 int                  w,
                                 int                  h,
                                 uint32_t             background) {
    /* Ray direction of the left-most column and step between adjacent columns. */
    CameraBasis basis = get_camera_basis(camera);
    float       rayDirX0;
    float       rayDirY0;
    float       rayStepX = 2.0f * basis.planeX / (float) w;
    float       rayStepY = 2.0f * basis.planeY / (float) w;
    column_ray(&basis, 0, w, &rayDirX0, &rayDirY0);

    for (int y = 0; y < h; y++) {
        uint32_t* row = pixels + (size_t) y * w;

        /*
         * p is the distance in pixels from the horizon to the center of this row.
         * At the exact horizon (p == 0) the row projects to infinity;
         * fill it with the background colour and move on.
         */
        float p = (float) y + 0.5f - (float) h / 2.0f;
        if (p == 0.0f) {
            for (int x = 0; x < w; x++) {
                row[x] = background;
            }
            continue;
        }

        /* Perpendicular distance from camera to the floor/ceiling plane. */
        float rowDistance = (0.5f * (float) h) / fabsf(p);

        /* World-space step between adjacent screen columns on this row. */
        float floorStepX = rowDistance * rayStepX;
        float floorStepY = rowDistance * rayStepY;

        /* World-space position of the leftmost pixel on this row. */
        float      startX  = camera->posX + rowDistance * rayDirX0;
        float      startY  = camera->posY + rowDistance * rayDirY0;

        const int* tileMap = (p > 0.0f) ? raycaster->floorMap : raycaster->ceilMap;

        for (int x = 0; x < w; x++) {
            float                 floorX  = startX + (float) x * floorStepX;
            float                 floorY  = startY + (float) x * floorStepY;
            const RaycastTexture* texture = NULL;

            /* Fractional position within the cell gives texture UVs. */
            float fracX = 0.0f;
            float fracY = 0.0f;
            if (floorX >= 0 && floorX < raycaster->width && floorY >= 0
                && floorY < raycaster->height) {
                /* Map cell the current world position falls inside. */
                int cellX = (int) floorX;
                int cellY = (int) floorY;
                texture   = find_texture(raycaster, tileMap[cellY * raycaster->width + cellX]);
                fracX     = floorX - (float) cellX;
                fracY     = floorY - (float) cellY;
            }

            row[x] = texture ? sample_texture(texture, fracX, fracY) : background;
        }
    }
}

/**
 * @brief Render all sprites in the raycaster as depth-tested billboards.
 *
 * This is an internal helper called by raycast_render_textured() after the
 * wall pass.  @p zBuffer holds the perpendicular wall distance for each
 * screen column; sprite pixels are only drawn where they are closer than
 * the corresponding wall.  Texture pixels with alpha == 0 are skipped.
 *
 * Sprites are rendered back-to-front (farthest first) so that closer
 * sprites correctly paint over farther ones when they overlap.
 *
 * @param raycaster The Raycaster instance.
 * @param camera    The active camera.
 * @param pixels    ARGB pixel buffer to draw into (w * h pixels).
 * @param w         Render width in pixels.
 * @param h         Render height in pixels.
 * @param zBuffer   Per-column perpendicular wall distances (length >= w).
 */
static void render_sprites(Raycaster*           raycaster,
                           const RaycastCamera* camera,
                           uint32_t*            pixels,
                           int                  w,
                           int                  h,
                           float*               zBuffer) {
    int n = raycaster->spriteCount;
    if (n == 0)
        return;

    SpriteOrder* order = (SpriteOrder*) malloc((size_t) n * sizeof(SpriteOrder));
    if (!order)
        return;

    for (int i = 0; i < n; i++) {
        float dx       = raycaster->sprites[i]->x - camera->posX;
        float dy       = raycaster->sprites[i]->y - camera->posY;
        order[i].index = i;
        order[i].dist  = dx * dx + dy * dy;
    }
    qsort(order, (size_t) n, sizeof(SpriteOrder), compare_sprite_order);

    /* Inverse camera matrix: transforms world-space offsets into camera space. */
    CameraBasis basis  = get_camera_basis(camera);
    float       invDet = 1.0f / (basis.planeX * basis.dirY - basis.dirX * basis.planeY);

    for (int s = 0; s < n; s++) {
        RaycastSprite* sprite = raycaster->sprites[order[s].index];
        if (!sprite->texture)
            continue;

        float spriteX = sprite->x - camera->posX;
        float spriteY = sprite->y - camera->posY;

        /* Camera-space transform. transformY is the perp. depth of the sprite. */
        float transformX = invDet * (basis.dirY * spriteX - basis.dirX * spriteY);
        float transformY = invDet * (-basis.planeY * spriteX + basis.planeX * spriteY);
        if (transformY <= 0.0f)
            continue; /* behind or on the camera plane */

        float spriteScreenX = (w / 2.0f) * (1.0f + transformX / transformY);

        /* Sprite occupies the same screen height as a wall at the same depth. */
        float spriteSize = (float) h / transformY;

        int   drawStartY = edge_to_pixel(((float) h - spriteSize) / 2.0f, h);
        int   drawEndY   = edge_to_pixel(((float) h + spriteSize) / 2.0f, h);
        int   drawStartX = edge_to_pixel(spriteScreenX - spriteSize / 2.0f, w);
        int   drawEndX   = edge_to_pixel(spriteScreenX + spriteSize / 2.0f, w);

        for (int stripe = drawStartX; stripe < drawEndX; stripe++) {
            /* Skip if a wall already owns this column. */
            if (transformY >= zBuffer[stripe])
                continue;

            float u = 0.5f + ((float) stripe + 0.5f - spriteScreenX) / spriteSize;
            for (int y = drawStartY; y < drawEndY; y++) {
                float    v     = 0.5f + ((float) y + 0.5f - (float) h / 2.0f) / spriteSize;
                uint32_t color = sample_texture(sprite->texture, u, v);
                /* Alpha == 0: transparent, skip. */
                if ((color >> 24) == 0)
                    continue;

                pixels[(size_t) y * w + stripe] = color;
            }
        }
    }

    free(order);
}

/**
 * @brief Copy a pixel buffer to the top-left corner of the display.
 *
 * @param renderer The SDL_Renderer to use for rendering.
 * @param pixels   ARGB pixel buffer (w * h pixels).
 * @param w        Width of the buffer in pixels.
 * @param h        Height of the buffer in pixels.
 */
static void render_pixels(SDL_Renderer* renderer, const uint32_t* pixels, int w, int h) {
    SDL_Texture* texture
        = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, w, h);
    if (!texture) {
        return;
    }

    SDL_FRect area = { 0.0f, 0.0f, (float) w, (float) h };
    SDL_SetTextureBlendMode(texture, SDL_BLENDMODE_NONE);
    SDL_SetTextureScaleMode(texture, SDL_SCALEMODE_NEAREST);
    if (SDL_UpdateTexture(texture, NULL, pixels, w * (int) sizeof(uint32_t))) {
        SDL_RenderTexture(renderer, texture, NULL, &area);
    }
    SDL_DestroyTexture(texture);
}

/**
 * @brief Render the Raycaster map with textures to the display.
 *
 * Renders textured floors and ceilings first (full-screen pre-pass via
 * render_floor_ceiling()), then draws textured wall slices, then composites
 * sprites on top using a per-column Z-buffer.
 * Cells whose floor/ceiling map entry is RAYCAST_EMPTY fall back to @p background.
 * Walls whose map entry is not the ID of a texture are drawn with the entry as their color.
 *
 * The view is drawn into a pixel buffer that replaces the rendering area in one step. Nothing is
 * drawn if a pointer is NULL, the size is not positive or memory runs out.
 *
 * @param raycaster The Raycaster instance to render.
 * @param camera The camera settings for rendering.
 * @param renderer The SDL_Renderer to use for rendering.
 * @param w The width of the rendering area.
 * @param h The height of the rendering area.
 * @param background The background color to use for empty spaces.
 */
void raycast_render_textured(Raycaster*           raycaster,
                             const RaycastCamera* camera,
                             SDL_Renderer*        renderer,
                             int                  w,
                             int                  h,
                             const int*           background) {
    if (!raycaster || !camera || !renderer || !background || w <= 0 || h <= 0) {
        return;
    }

    /* zBuffer holds the perpendicular wall distance of each column for sprite occlusion testing. */
    uint32_t* pixels  = (uint32_t*) malloc((size_t) w * h * sizeof(uint32_t));
    float*    zBuffer = (float*) malloc((size_t) w * sizeof(float));
    if (!pixels || !zBuffer) {
        free(pixels);
        free(zBuffer);
        return;
    }

    /* Floor/ceiling pre-pass — covers every pixel so the wall loop below
     * only needs to draw the wall slices themselves. */
    CameraBasis basis = get_camera_basis(camera);
    render_floor_ceiling(raycaster, camera, pixels, w, h, (uint32_t) *background);

    for (int x = 0; x < w; x++) {
        float      rayDirX;
        float      rayDirY;
        RaycastHit hit;
        column_ray(&basis, x, w, &rayDirX, &rayDirY);
        cast_ray(raycaster, camera->posX, camera->posY, rayDirX, rayDirY, &hit);

        /* Record wall depth so sprites can test occlusion later. */
        zBuffer[x] = hit.hit ? hit.distance : 1e30f;
        if (!hit.hit) {
            continue;
        }

        float                 wallHeight = h / hit.distance;
        int                   wallTop    = edge_to_pixel((h - wallHeight) / 2.0f, h);
        int                   wallBottom = edge_to_pixel((h + wallHeight) / 2.0f, h);
        const RaycastTexture* texture    = find_texture(raycaster, hit.textureId);

        for (int y = wallTop; y < wallBottom; y++) {
            uint32_t color = (uint32_t) hit.textureId;
            if (texture) {
                float v = 0.5f + ((float) y + 0.5f - (float) h / 2.0f) / wallHeight;
                color   = sample_texture(texture, hit.wallX, v);
                if (hit.side == 1) {
                    /* Halve red, green and blue. */
                    color = (color & 0xFF000000u) | ((color >> 1) & 0x007F7F7Fu);
                }
            }
            pixels[(size_t) y * w + x] = color;
        }
    }

    /* Sprite pass: composite sprites in front of walls using the Z-buffer. */
    render_sprites(raycaster, camera, pixels, w, h, zBuffer);
    render_pixels(renderer, pixels, w, h);
    free(zBuffer);
    free(pixels);
}

/**
 * @brief Fill a rectangle of map cells in 2D mode with the current draw color.
 *
 * The edges are rounded down to whole pixels so that neighboring cells leave no gaps, and the
 * rectangle is at least one pixel wide and high.
 *
 * @param renderer The SDL_Renderer to use for rendering.
 * @param x The x coordinate of the first cell.
 * @param y The y coordinate of the first cell.
 * @param w The number of cells in each row.
 * @param h The number of rows.
 * @param scale The size of a cell in pixels.
 */
static void render_cells(SDL_Renderer* renderer, int x, int y, int w, int h, float scale) {
    SDL_FRect rect = { floorf(x * scale), floorf(y * scale), 0.0f, 0.0f };
    rect.w         = SDL_max(floorf((x + w) * scale) - rect.x, 1.0f);
    rect.h         = SDL_max(floorf((y + h) * scale) - rect.y, 1.0f);
    if (rect.w == 1.0f && rect.h == 1.0f) {
        SDL_RenderPoint(renderer, rect.x, rect.y); // Faster than a rectangle
    } else {
        SDL_RenderFillRect(renderer, &rect);
    }
}

/**
 * @brief Render the Raycaster map in 2D mode to the display.
 *
 * This function renders the Raycaster map in a 2D view using the provided SDL_Renderer, with the
 * rays that raycast_render() and raycast_render_textured() cast from the camera.
 *
 * Nothing is drawn if raycaster, camera or renderer is NULL or the scale is not positive.
 *
 * @param raycaster The Raycaster instance to render.
 * @param camera The camera whose position, direction and field of view the rays show.
 * @param renderer The SDL_Renderer to use for rendering.
 * @param w The number of rays to draw across the field of view.
 * @param scale The size of a map cell in pixels.
 * @param background The color to use for empty cells, or NULL to leave them undrawn.
 * @param wallColor The color to use for the walls of a textured map, or NULL to leave them undrawn.
 *                  Untextured maps use the color of each cell instead.
 * @param rayColor The color to use for rendering rays, or NULL to draw no rays.
 */
void raycast_render_2d(Raycaster*           raycaster,
                       const RaycastCamera* camera,
                       SDL_Renderer*        renderer,
                       int                  w,
                       float                scale,
                       const int*           background,
                       const int*           wallColor,
                       const int*           rayColor) {
    if (!raycaster || !camera || !renderer || !(scale > 0.0f)) {
        return;
    }

    // Render the map
    if (background) {
        raycast_set_draw_color(renderer, background);
        render_cells(renderer, 0, 0, raycaster->width, raycaster->height, scale);
    }
    for (int y = 0; y < raycaster->height; y++) {
        const int* row = raycaster->map + y * raycaster->width;
        int        end;
        for (int x = 0; x < raycaster->width; x = end) {
            // Draw neighboring cells with the same value as one rectangle
            end = x + 1;
            while (end < raycaster->width && row[end] == row[x]) {
                end++;
            }

            const int* color = raycaster->textured ? wallColor : &row[x];
            if (color && !is_empty(raycaster, row[x])) {
                raycast_set_draw_color(renderer, color);
                render_cells(renderer, x, y, end - x, 1, scale);
            }
        }
    }

    // Render the rays
    if (!rayColor) {
        return;
    }
    raycast_set_draw_color(renderer, rayColor);
    CameraBasis basis = get_camera_basis(camera);
    for (int x = 0; x < w; x++) {
        float      rayDirX;
        float      rayDirY;
        RaycastHit hit;
        column_ray(&basis, x, w, &rayDirX, &rayDirY);
        cast_ray(raycaster, camera->posX, camera->posY, rayDirX, rayDirY, &hit);
        float endX;
        float endY;
        if (hit.hit) {
            endX = (camera->posX + rayDirX * hit.distance) * scale;
            endY = (camera->posY + rayDirY * hit.distance) * scale;
        } else if (camera->posX >= 0 && camera->posX <= raycaster->width && camera->posY >= 0
                   && camera->posY <= raycaster->height) {
            // End the ray on the last pixel before it leaves the map
            float distanceX = (rayDirX == 0)
                                  ? INFINITY
                                  : ((rayDirX > 0) * raycaster->width - camera->posX) / rayDirX;
            float distanceY = (rayDirY == 0)
                                  ? INFINITY
                                  : ((rayDirY > 0) * raycaster->height - camera->posY) / rayDirY;
            float distance  = fminf(distanceX, distanceY);
            endX            = fminf((camera->posX + rayDirX * distance) * scale,
                         raycaster->width * scale - 1.0f);
            endY            = fminf((camera->posY + rayDirY * distance) * scale,
                         raycaster->height * scale - 1.0f);
        } else {
            continue; // A camera outside the map sees nothing
        }
        SDL_RenderLine(renderer, camera->posX * scale, camera->posY * scale, endX, endY);
    }
}

/**
 * @brief Rotate the camera by a given angle.
 *
 * The direction vector and the camera plane are rotated together.
 *
 * @param camera The camera to rotate.
 * @param angle The angle in radians to rotate the camera. Positive values rotate clockwise.
 */
void raycast_rotate_camera(RaycastCamera* camera, float angle) {
    if (!camera) {
        return;
    }
    float cosAngle  = cosf(angle);
    float sinAngle  = sinf(angle);
    float oldDirX   = camera->dirX;
    float oldPlaneX = camera->planeX;
    camera->dirX    = camera->dirX * cosAngle - camera->dirY * sinAngle;
    camera->dirY    = oldDirX * sinAngle + camera->dirY * cosAngle;
    camera->planeX  = camera->planeX * cosAngle - camera->planeY * sinAngle;
    camera->planeY  = oldPlaneX * sinAngle + camera->planeY * cosAngle;
}

/**
 * @brief Set the SDL_Renderer draw color based on a int.
 *
 * This function extracts the ARGB components from the int and sets the SDL_Renderer
 * draw color accordingly.
 *
 * @param renderer The SDL_Renderer to set the draw color for.
 * @param color Pointer to the int to use for setting the draw color.
 */
void raycast_set_draw_color(SDL_Renderer* renderer, const int* color) {
    uint32_t c = (uint32_t) *color;
    SDL_SetRenderDrawColor(renderer, (c >> 16) & 0xFF, (c >> 8) & 0xFF, c & 0xFF, (c >> 24) & 0xFF);
}

/**
 * @brief Get the version of the libraycast library.
 *
 * @return A string containing the version of the libraycast library.
 */
const char* raycast_version(void) { return RAYCAST_VERSION; }

/**
 * @brief Return the index of a texture already registered with the raycaster,
 *        or add it and return the new index.
 *
 * @param raycaster The raycaster instance.
 * @param texture   The texture to look up or register.
 * @return Index of the texture in raycaster->textures, or -1 on allocation failure.
 */
static int get_or_add_texture(Raycaster* raycaster, RaycastTexture* texture) {
    int texId = raycaster->textureCount;
    for (int i = 0; i < raycaster->textureCount; i++) {
        if (raycaster->textures[i] == texture) {
            return i;
        }
        if (!raycaster->textures[i] && texId == raycaster->textureCount) {
            texId = i; /* first slot left by a removed texture */
        }
    }

    if (texId == raycaster->textureCount) {
        RaycastTexture** newTextures
            = (RaycastTexture**) realloc(raycaster->textures,
                                         (raycaster->textureCount + 1) * sizeof(RaycastTexture*));
        if (!newTextures) {
            return -1;
        }
        raycaster->textures = newTextures;
        raycaster->textureCount++;
    }

    raycaster->textures[texId] = texture;
    return texId;
}
