#include "util.h"

#define TURN_SPEED     3.0f
#define MAX_FRAME_TIME 0.1f

/**
 * @brief Get the time since the previous call
 *
 * The time is limited to MAX_FRAME_TIME, so that the camera does not jump after a pause.
 *
 * @param last Time of the previous call in nanoseconds, updated to the current time
 * @return float The time in seconds
 */
float frame_time(Uint64* last) {
    Uint64 now     = SDL_GetTicksNS();
    float  seconds = (float) (now - *last) / SDL_NS_PER_SECOND;
    *last          = now;
    return SDL_min(seconds, MAX_FRAME_TIME);
}

/**
 * @brief Move and rotate the camera according to the keys that are held down
 *
 * @param keys Key states indexed by scancode, non-zero if held down
 * @param camera The camera to update
 * @param raycaster The raycaster used for collision checks
 * @param speed Movement speed in map cells per second
 * @param seconds Time since the previous call
 * @param draw Set to 1 if the camera was updated
 */
void handle_keypresses(
    int* keys, RaycastCamera* camera, Raycaster* raycaster, float speed, float seconds, int* draw) {
    float distance = speed * seconds;
    float angle    = TURN_SPEED * seconds;
    if (keys[SDL_SCANCODE_W]) {
        raycast_move_camera_with_collision(raycaster, camera, RAYCAST_FORWARD, distance);
        *draw = 1;
    }
    if (keys[SDL_SCANCODE_S]) {
        raycast_move_camera_with_collision(raycaster, camera, RAYCAST_BACKWARD, distance);
        *draw = 1;
    }
    if (keys[SDL_SCANCODE_A]) {
        raycast_move_camera_with_collision(raycaster, camera, RAYCAST_LEFT, distance);
        *draw = 1;
    }
    if (keys[SDL_SCANCODE_D]) {
        raycast_move_camera_with_collision(raycaster, camera, RAYCAST_RIGHT, distance);
        *draw = 1;
    }
    if (keys[SDL_SCANCODE_Q]) {
        raycast_rotate_camera(camera, -angle);
        *draw = 1;
    }
    if (keys[SDL_SCANCODE_E]) {
        raycast_rotate_camera(camera, angle);
        *draw = 1;
    }
}
