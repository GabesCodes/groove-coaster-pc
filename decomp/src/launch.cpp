/**
 * @file
 * Picks the direction in which a hit mark is thrown off. See Judge::PlaceEffect().
 */
#include <stdlib.h>
#include "judge.h"

/** The camera of the current frame. Called by Judge::PlaceEffect(). */
// FUNCTION: GC471 0x005d4e10
static ViewPoint* CameraView()
{
    return &Stages()->View();
}

/** The avatar's place on the path one frame earlier. Called by Judge::PlaceEffect(). */
// FUNCTION: GC471 0x005d4e30
static Vec3* PathBefore()
{
    return &Stages()->Before();
}

/** The avatar's place on the path now. Called by Judge::PlaceEffect(). */
// FUNCTION: GC471 0x005d4e50
static Vec3* PathHere()
{
    return &Stages()->Here();
}

// FUNCTION: GC471 0x005d5de0
void Judge::PlaceEffect(unsigned lane, MarkState* state)
{
    if (state != NULL && state->placed != true) {
        Note* note = &lanes[lane][current[lane]];
        if (note->unknown28 == 1) {
            // Anywhere in front of the player, seen from the camera.
            ViewPoint* theView = CameraView();
            Vec3 wayNo;
            wayNo.Set(*PathHere());
            wayNo -= *PathBefore();
            wayNo.Normalize();
            Vec3 axis = theView->eye;
            axis -= theView->target;
            axis.Normalize();
            Matrix turnData;
            turnData.Identity();
            turnData.Rotate(axis, (float)(rand() % 270 + 45));
            Vec3 thrown = wayNo;
            thrown.Transform(turnData);
            thrown.Normalize();
            thrown *= 1.0f;
            *(Vec3*)state->position = thrown;
        } else if (note->unknown28 == 2) {
            // To the side of the path.
            ViewPoint* theView = CameraView();
            Vec3 wayNo;
            wayNo.Set(*PathBefore());
            wayNo -= *PathHere();
            wayNo.Normalize();
            Vec3 axis = theView->eye;
            axis -= theView->target;
            axis.Normalize();
            Vec3 thrown = wayNo;
            thrown.Cross(axis);
            thrown.Normalize();
            thrown *= 1.0f;
            *(Vec3*)state->position = thrown;
        } else {
            ((Vec3*)state->position)->Place(0.0f, 0.0f, 0.0f);
        }
        state->placed = true;
    }
}
