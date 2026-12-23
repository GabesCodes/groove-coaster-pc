// The gameplay camera's projections and the step from stage to screen.
#include "vector.h"
#include <windows.h>

// FUNCTION: GC471 0x0063f5f0
Matrix PerspectiveView(const ViewPoint& view, float zoom)
{
    float fov = 75.0f * zoom;
    float aspect = (float)ScreenWidth() / (float)ScreenHeight();
    Matrix result;
    result.Perspective(fov, aspect, 1.0f, 1000.0f);
    return result;
}

// FUNCTION: GC471 0x0063f660
Matrix ParallelView(const ViewPoint& view, float zoom)
{
    float fovNo = 75.0f * zoom;
    float aspect = (float)ScreenWidth() / (float)ScreenHeight();
    Matrix myInverse;
    myInverse.Perspective(fovNo, aspect, 1.0f, 1000.0f);
    myInverse.Invert();
    Vec3 edgeNo;
    edgeNo.Place(1.0f, 0.0f, 0.0f);
    edgeNo.Transform(myInverse);
    Vec3 aheadId = view.target;
    aheadId.Subtract(view.eye);
    float distance = aheadId.Length();
    float width = distance * edgeNo.x;
    float height = width / aspect;
    Matrix done;
    done.Orthographic(-width, width, -height, height, 1.0f, 1000.0f);
    return done;
}

// FUNCTION: GC471 0x0063f7b0
Matrix Projection(const ViewPoint& view, float zoom)
{
    if (view.parallel >= 1.0f) {
        return PerspectiveView(view, zoom);
    } else if (view.parallel <= 0.0f) {
        return ParallelView(view, zoom);
    }
    Matrix firstNo = PerspectiveView(view, zoom);
    Matrix second = ParallelView(view, zoom);
    Matrix theBlend = firstNo;
    theBlend.Subtract(second);
    theBlend.Scale(max(0.0f, min(1.0f, view.parallel * view.parallel * view.parallel)));
    second.Add(theBlend);
    return second;
}

// FUNCTION: GC471 0x00643b10
Vec3 ToScreen(const Vec3& point, const Matrix& projection, const Matrix& view)
{
    int halfWidth = ScreenWidth() / 2;
    int pHalfHeight = ScreenHeight() / 2;
    Vec4 place;
    place.x = point.x;
    place.y = point.y;
    place.z = point.z;
    place.w = 1.0f;
    place.Transform(view);
    place.Transform(projection);
    place.w = abs(place.w);
    place.x /= place.w;
    place.y /= place.w;
    place.z /= place.w;
    Vec3 result;
    result.x = halfWidth * place.x + halfWidth;
    result.y = pHalfHeight * place.y + pHalfHeight;
    result.z = place.z;
    return result;
}
