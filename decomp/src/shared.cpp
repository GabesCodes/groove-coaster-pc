// Constructors and small accessors that the original pools with other inline code.
#include "vector.h"
#include "note.h"
#include "stage.h"
#include "judge.h"
#include "reader.h"
#include <string.h>

/**
 * Converts an angle. The same as ToRadians(), in another part of the original.
 * @param degrees  Angle in degrees.
 * @return Radians.
 * @callers Matrix::Rotate()
 */
float DegreesToRadians(float degrees);

// FUNCTION: GC471 0x00412190 ??0Color@@QAE@XZ
Color::Color() : r(1.0f), g(1.0f), b(1.0f), a(1.0f)
{
}

// FUNCTION: GC471 0x00424820 ??0Rotation@@QAE@ABU0@@Z
Rotation::Rotation(const Rotation& other)
{
    Set(other);
}

// FUNCTION: GC471 0x00424840
void Vec3::Set(const Vec3& other)
{
    x = other.x;
    y = other.y;
    z = other.z;
}

// FOLDED: GC471 0x00424840
void Rotation::Set(const Rotation& other)
{
    yaw = other.yaw;
    pitch = other.pitch;
    roll = other.roll;
}

// FUNCTION: GC471 0x00424c50
Note::~Note()
{
}

// Same machine code as Vec3::Place, so the original keeps one copy.
void Rotation::Place(float newYaw, float newPitch, float newRoll)
{
    yaw = newYaw;
    pitch = newPitch;
    roll = newRoll;
}

// FUNCTION: GC471 0x00435f90
void Vec3::Place(float newX, float newY, float newZ)
{
    x = newX;
    y = newY;
    z = newZ;
}

// FUNCTION: GC471 0x00435fc0
void Vec4::Set(const Vec4& other)
{
    x = other.x;
    y = other.y;
    z = other.z;
    w = other.w;
}

// FOLDED: GC471 0x00435fc0
void Color::Set(const Color& other)
{
    r = other.r;
    g = other.g;
    b = other.b;
    a = other.a;
}

// FUNCTION: GC471 0x00436000
void Color::Place(float newR, float newG, float newB, float newA)
{
    r = newR;
    g = newG;
    b = newB;
    a = newA;
}

// FUNCTION: GC471 0x00437d80 ??0Color@@QAE@ABU0@@Z
Color::Color(const Color& other) : r(other.r), g(other.g), b(other.b), a(other.a)
{
}

// FUNCTION: GC471 0x00437dc0
Color& Color::operator=(const Color& other)
{
    Set(other);
    return *this;
}

// FUNCTION: GC471 0x00436b40
void Matrix::Rotate(const Vec3& axis, float degrees)
{
    RotateAbout(axis, DegreesToRadians(degrees));
}

// FUNCTION: GC471 0x00436b70 ??0Rotation@@QAE@XZ
Rotation::Rotation() : yaw(0.0f), pitch(0.0f), roll(0.0f)
{
}

// FUNCTION: GC471 0x00436ba0
bool Rotation::IsSet() const
{
    return (yaw != 0.0f || pitch != 0.0f || roll != 0.0f) ? true : false;
}

// FUNCTION: GC471 0x00436bf0
int StageData::TempoIndex(int time)
{
    return KeyIndex(time, tempoTimes, tempoCount);
}

// FUNCTION: GC471 0x00436c20
int StageData::PathKeyIndex(int time)
{
    return KeyIndex(time, pathTimes, pathCount);
}

// FUNCTION: GC471 0x00436c50
int StageData::CameraIndex(int time)
{
    return KeyIndex(time, cameraTimes, cameraCount);
}

// FUNCTION: GC471 0x00436dd0
CameraKey::CameraKey()
{
}

// FUNCTION: GC471 0x00436df0
EffectKey::EffectKey()
{
}

// FUNCTION: GC471 0x00436e70
Note::Note()
{
}

// FUNCTION: GC471 0x0043bff0
Quaternion::Quaternion() : w(1.0f), x(0.0f), y(0.0f), z(0.0f)
{
}

// FUNCTION: GC471 0x0043c750
void CopyBytes(const char* from, int fromAt, char* to, int toAt, int count)
{
    memcpy(to + toAt, from + fromAt, count);
}

// FUNCTION: GC471 0x005e8d80
float DegreesToRadians(float degrees)
{
    return degrees * 0.0174532925f;
}

// FOLDED: GC471 0x0040b800
ViewPoint::ViewPoint()
{
}

// FUNCTION: GC471 0x0043be20
bool Judge::IsMuted(unsigned lane)
{
    bool result = true;
    if (lane < muted.size())
        result = muted[lane];
    return result;
}

// FUNCTION: GC471 0x0043b770
int StageData::RouteIndex(int time)
{
    return KeyIndex(time, routeTimes, routeCount);
}

// FUNCTION: GC471 0x0043b7a0
int StageData::EventIndex(int time)
{
    return KeyIndex(time, eventTimes, eventCount);
}

// FUNCTION: GC471 0x004121c0
int StageData::BackIndex(int time)
{
    return KeyIndex(time, backTimes, backCount);
}

// FUNCTION: GC471 0x00405b00
bool ModelPose::HasModel()
{
    return model != NULL;
}

// FOLDED: GC471 0x00436000
void Vec4::Place(float newX, float newY, float newZ, float newW)
{
    x = newX;
    y = newY;
    z = newZ;
    w = newW;
}

// FUNCTION: GC471 0x0043b5e0
Color& Color::operator+=(const Color& other)
{
    r += other.r;
    g += other.g;
    b += other.b;
    a += other.a;
    return *this;
}

// FUNCTION: GC471 0x0043b640
Color& Color::operator-=(const Color& other)
{
    r -= other.r;
    g -= other.g;
    b -= other.b;
    a -= other.a;
    return *this;
}

// FUNCTION: GC471 0x0043b6a0
Color& Color::operator*=(float by)
{
    r *= by;
    g *= by;
    b *= by;
    a *= by;
    return *this;
}

// FUNCTION: GC471 0x00437e00
int Judge::Feedback()
{
    return feedback;
}

// FUNCTION: GC471 0x00422c30
int Judge::FeedbackAngle()
{
    return feedbackAngle;
}

// FUNCTION: GC471 0x0043b820
unsigned Judge::Shields()
{
    return shields;
}

// FUNCTION: GC471 0x00437ea0
unsigned Judge::Breaks()
{
    return breaks;
}

// FUNCTION: GC471 0x006362c0
int CGameData::StageCount()
{
    return stageCount;
}

// FUNCTION: GC471 0x00636350
int CGameData::StagesLeft()
{
    return stagesLeft;
}

// FUNCTION: GC471 0x00436810
int StageData::EffectIndex(int time)
{
    return KeyIndex(time, effectTimes, effectCount);
}
