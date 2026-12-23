// Vector, rotation and matrix math used by note setup and the camera.
#include "vector.h"
#include <string.h>

/** Sine of 0 to 90 degrees in steps of 1/8 degree, see `sine.cpp`. */
// GLOBAL: GC471 0x00780030
extern float kSine[721];

// FUNCTION: GC471 0x005dee70
void Color::Unpack(int rgba)
{
    r = ((rgba >> 24) & 255) / 255.0f;
    g = ((rgba >> 16) & 255) / 255.0f;
    b = ((rgba >> 8) & 255) / 255.0f;
    a = (rgba & 255) / 255.0f;
}

// FUNCTION: GC471 0x005ded50
float SineOf(float degrees)
{
    int stepId = (int)(degrees * 8.0f) % 2880;
    float sine;
    while (stepId < 0)
        stepId += 2880;
    if (stepId <= 1440) {
        if (stepId > 720)
            stepId = 1440 - stepId;
        sine = kSine[stepId];
    } else {
        stepId = 2880 - stepId;
        if (stepId > 720)
            stepId = 1440 - stepId;
        sine = -kSine[stepId];
    }
    return sine;
}

// FUNCTION: GC471 0x005def00
Matrix Quaternion::ToMatrix() const
{
    float qw = w;
    float qx = x;
    float qy = y;
    float qz = z;
    float xxNow = 2.0f * qx * qx;
    float pYy = 2.0f * qy * qy;
    float zz = 2.0f * qz * qz;
    float xy = 2.0f * qx * qy;
    float yz = 2.0f * qy * qz;
    float zx = 2.0f * qz * qx;
    float curWx = 2.0f * qw * qx;
    float wy = 2.0f * qw * qy;
    float wz = 2.0f * qw * qz;
    float oneMade[4][4] = {
        {1.0f - pYy - zz, xy + wz, zx - wy, 0.0f},
        {xy - wz, 1.0f - xxNow - zz, yz + curWx, 0.0f},
        {zx + wy, yz - curWx, 1.0f - xxNow - pYy, 0.0f},
        {0.0f, 0.0f, 0.0f, 1.0f},
    };
    return *(const Matrix*)oneMade;
}

// FUNCTION: GC471 0x005dfd20
void Matrix::Viewport(float x, float y, float width, float height)
{
    Identity();
    m[0][0] = width / 2.0f;
    m[3][0] = width / 2.0f + x;
    m[1][1] = -height / 2.0f;
    m[3][1] = height / 2.0f + y;
}

// FUNCTION: GC471 0x005df170
void Matrix::Orthographic(float left, float right, float bottom, float top, float nearZ, float farZ)
{
    float width = right - left;
    float height = top - bottom;
    float depth = farZ - nearZ;
    m[0][0] = 2.0f / width;
    m[0][1] = 0.0f;
    m[0][2] = 0.0f;
    m[0][3] = 0.0f;
    m[1][0] = 0.0f;
    m[1][1] = 2.0f / height;
    m[1][2] = 0.0f;
    m[1][3] = 0.0f;
    m[2][0] = 0.0f;
    m[2][1] = 0.0f;
    m[2][2] = -1.0f / depth;
    m[2][3] = 0.0f;
    m[3][0] = -(right + left) / width;
    m[3][1] = -(top + bottom) / height;
    m[3][2] = -nearZ / depth;
    m[3][3] = 1.0f;
}

// FUNCTION: GC471 0x005df250
void Matrix::Subtract(const Matrix& other)
{
    for (int i = 0; i < 4; i++) {
        for (int j = 0; j < 4; j++)
            m[j][i] -= other.m[j][i];
    }
}

// FUNCTION: GC471 0x005df2d0
void Matrix::Add(const Matrix& other)
{
    for (int i = 0; i < 4; i++) {
        for (int j = 0; j < 4; j++)
            m[j][i] += other.m[j][i];
    }
}

// FUNCTION: GC471 0x005df350
void Matrix::Scale(float by)
{
    for (int i = 0; i < 4; i++) {
        for (int j = 0; j < 4; j++)
            m[j][i] *= by;
    }
}

// FUNCTION: GC471 0x005df3c0
void Matrix::Copy(const Matrix& other)
{
    memcpy(m, other.m, sizeof m);
}

// FUNCTION: GC471 0x005df3e0
void Matrix::Transpose()
{
    float value;
    for (int i = 0; i < 4; i++) {
        for (int j = i + 1; j < 4; j++) {
            value = m[i][j];
            m[i][j] = m[j][i];
            m[j][i] = value;
        }
    }
}

// FUNCTION: GC471 0x005df470
void Matrix::Identity()
{
    memset(m, 0, sizeof m);
    m[0][0] = 1.0f;
    m[1][1] = 1.0f;
    m[2][2] = 1.0f;
    m[3][3] = 1.0f;
}

// FUNCTION: GC471 0x005df4b0
void Vec3::Divide(float by)
{
    x /= by;
    y /= by;
    z /= by;
}

// FUNCTION: GC471 0x005df630
void Vec3::Take(const Vec4& other)
{
    x = other.x;
    y = other.y;
    z = other.z;
}

// FUNCTION: GC471 0x005df4f0
void Vec3::Scale(float by)
{
    x *= by;
    y *= by;
    z *= by;
}

// FUNCTION: GC471 0x005df530
void Vec3::Subtract(const Vec3& other)
{
    x -= other.x;
    y -= other.y;
    z -= other.z;
}

// FUNCTION: GC471 0x005df570
void Vec3::Add(const Vec3& other)
{
    x += other.x;
    y += other.y;
    z += other.z;
}

// FUNCTION: GC471 0x005df5b0
void Vec3::Cross(const Vec3& other)
{
    float theNewX = y * other.z - z * other.y;
    float newY = z * other.x - x * other.z;
    float newZ = x * other.y - y * other.x;
    x = theNewX;
    y = newY;
    z = newZ;
}

// FUNCTION: GC471 0x005df660
Vec3& Vec3::operator*=(float by)
{
    x *= by;
    y *= by;
    z *= by;
    return *this;
}

// FUNCTION: GC471 0x005df6a0
Vec3& Vec3::operator-=(const Vec3& other)
{
    x -= other.x;
    y -= other.y;
    z -= other.z;
    return *this;
}

// FUNCTION: GC471 0x005df6f0
Vec3& Vec3::operator+=(const Vec3& other)
{
    x += other.x;
    y += other.y;
    z += other.z;
    return *this;
}

// FUNCTION: GC471 0x005df740
Vec3& Vec3::operator=(const Vec3& other)
{
    x = other.x;
    y = other.y;
    z = other.z;
    return *this;
}

// FUNCTION: GC471 0x005df780
float ToDegrees(float radians)
{
    return radians * 57.29577951308232f;
}

// FUNCTION: GC471 0x005df790
float ToRadians(float degrees)
{
    return degrees * 0.017453292519943295f;
}

// FUNCTION: GC471 0x005df880
float AngleOf(float y, float x)
{
    float radians = atan2(y, x);
    float degrees = ToDegrees(radians);
    return degrees;
}

// FUNCTION: GC471 0x005df8c0
float CosineOf(float degrees)
{
    float result = SineOf(90.0f - degrees);
    return result;
}

// FUNCTION: GC471 0x005df8f0
float CosineRadians(float radians)
{
    return CosineOf(ToDegrees(radians));
}

// FUNCTION: GC471 0x005df910
float SineRadians(float radians)
{
    return SineOf(ToDegrees(radians));
}

// FUNCTION: GC471 0x005df990
void Quaternion::SetEuler(float pitch, float yaw, float roll)
{
    float cp = cos(pitch / 2.0f);
    float myCy = cos(yaw / 2.0f);
    float cr = cos(roll / 2.0f);
    float spNo = sin(pitch / 2.0f);
    float mySy = sin(yaw / 2.0f);
    float curSr = sin(roll / 2.0f);
    w = cr * cp * myCy + curSr * spNo * mySy;
    x = cr * spNo * myCy + curSr * cp * mySy;
    y = cr * cp * mySy - curSr * spNo * myCy;
    z = curSr * cp * myCy - cr * spNo * mySy;
}

// FUNCTION: GC471 0x005dfaa0
Matrix Rotation::ToMatrix() const
{
    Quaternion turn;
    turn.SetEuler(-ToRadians(pitch), ToRadians(yaw), ToRadians(roll));
    return turn.ToMatrix();
}

// FUNCTION: GC471 0x005dfb60
ViewPoint& ViewPoint::operator=(const ViewPoint& other)
{
    eye.Set(other.eye);
    target.Set(other.target);
    up.Set(other.up);
    tilted = other.tilted;
    parallel = other.parallel;
    return *this;
}

// FUNCTION: GC471 0x005dfbc0
void ViewPoint::Assign(const ViewPoint& other)
{
    eye.Set(other.eye);
    target.Set(other.target);
    up.Set(other.up);
    tilted = other.tilted;
    parallel = other.parallel;
}

// FUNCTION: GC471 0x005dfc20
void Matrix::Perspective(float fov, float aspect, float nearZ, float farZ)
{
    float half = ToRadians(fov / 2.0f);
    float sine = SineRadians(half);
    float newCosine = CosineRadians(half);
    float scale = newCosine / sine;
    m[0][0] = scale / aspect;
    m[0][1] = 0.0f;
    m[0][2] = 0.0f;
    m[0][3] = 0.0f;
    m[1][0] = 0.0f;
    m[1][1] = scale;
    m[1][2] = 0.0f;
    m[1][3] = 0.0f;
    m[2][0] = 0.0f;
    m[2][1] = 0.0f;
    m[2][2] = -(farZ + nearZ) / (farZ - nearZ);
    m[2][3] = -1.0f;
    m[3][0] = 0.0f;
    m[3][1] = 0.0f;
    m[3][2] = -(2.0f * farZ * nearZ) / (farZ - nearZ);
    m[3][3] = 0.0f;
}

// FUNCTION: GC471 0x005dfdc0
void Matrix::Translation(float x, float y, float z)
{
    Identity();
    m[3][0] = x;
    m[3][1] = y;
    m[3][2] = z;
}

// FUNCTION: GC471 0x005dfdf0
void Matrix::Multiply(const Matrix& other)
{
    Matrix accepted;
    float aId;
    float b;
    float c;
    float theD;
    float sum;
    for (int i = 0; i < 4; i++) {
        aId = m[0][i];
        b = m[1][i];
        c = m[2][i];
        theD = m[3][i];
        for (int j = 0; j < 4; j++) {
            sum = 0.0f;
            sum += aId * other.m[j][0];
            sum += b * other.m[j][1];
            sum += c * other.m[j][2];
            sum += theD * other.m[j][3];
            accepted.m[j][i] = sum;
        }
    }
    Copy(accepted);
}

// FUNCTION: GC471 0x005dfef0
Vec4 Vec4::Transform(const Matrix& matrix)
{
    Vec4 result;
    result.x = x * matrix.m[0][0] + y * matrix.m[1][0] + z * matrix.m[2][0] + w * matrix.m[3][0];
    result.y = x * matrix.m[0][1] + y * matrix.m[1][1] + z * matrix.m[2][1] + w * matrix.m[3][1];
    result.z = x * matrix.m[0][2] + y * matrix.m[1][2] + z * matrix.m[2][2] + w * matrix.m[3][2];
    result.w = x * matrix.m[0][3] + y * matrix.m[1][3] + z * matrix.m[2][3] + w * matrix.m[3][3];
    Set(result);
    return result;
}

// FUNCTION: GC471 0x005e0010
Vec3 Vec3::Transform(const Matrix& matrix)
{
    Vec3 result;
    result.x = x * matrix.m[0][0] + y * matrix.m[1][0] + z * matrix.m[2][0] + matrix.m[3][0];
    result.y = x * matrix.m[0][1] + y * matrix.m[1][1] + z * matrix.m[2][1] + matrix.m[3][1];
    result.z = x * matrix.m[0][2] + y * matrix.m[1][2] + z * matrix.m[2][2] + matrix.m[3][2];
    Set(result);
    return result;
}

// FUNCTION: GC471 0x005e01d0
Vec3 Rotation::Forward(float distance) const
{
    Matrix turn = ToMatrix();
    Vec3 result;
    result.Place(0.0f, 0.0f, distance);
    result.Transform(turn);
    return result;
}

// FUNCTION: GC471 0x005e0300
void Matrix::Invert()
{
    Matrix work = *this;
    Matrix result;
    unsigned i;
    unsigned k;
    float valueValue;
    result.Identity();
    for (unsigned row = 0; row < 4; row++) {
        unsigned onePivot = row;
        unsigned j;
        for (j = row + 1; j < 4; j++) {
            if (abs(work.m[row][j]) > abs(work.m[row][onePivot]))
                onePivot = j;
        }
        if (work.m[onePivot][row] == 0.0f) {
            Identity();
            return;
        }
        for (i = 0; i < 4; i++) {
            valueValue = work.m[i][row];
            work.m[i][row] = work.m[i][onePivot];
            work.m[i][onePivot] = valueValue;
            valueValue = result.m[i][row];
            result.m[i][row] = result.m[i][onePivot];
            result.m[i][onePivot] = valueValue;
        }
        valueValue = work.m[row][row];
        for (i = 0; i < 4; i++) {
            work.m[i][row] /= valueValue;
            result.m[i][row] /= valueValue;
        }
        for (k = 0; k < 4; k++) {
            if (k != row) {
                valueValue = work.m[row][k];
                for (i = 0; i < 4; i++) {
                    work.m[i][k] -= work.m[i][row] * valueValue;
                    result.m[i][k] -= result.m[i][row] * valueValue;
                }
            }
        }
    }
    *this = result;
}

// FUNCTION: GC471 0x005e0670
float Vec3::Length()
{
    return sqrt(x * x + y * y + z * z);
}

// FUNCTION: GC471 0x005e06b0
void Vec3::Normalize()
{
    float length = Length();
    if (length > 0.0f)
        length = 1.0f / length;
    else
        length = 0.0f;
    x *= length;
    y *= length;
    z *= length;
}

// FUNCTION: GC471 0x005e0710
void Rotation::FromDirection(const Vec3& direction)
{
    Vec3 theUnit = direction;
    theUnit.Normalize();
    Vec3 flat = theUnit;
    flat.y = 0.0f;
    float turn = 0.0f;
    if (theUnit.x != 0.0f)
        turn = AngleOf(theUnit.x, theUnit.z);
    else if (theUnit.z < 0.0f)
        turn = 180.0f;
    float lift = 0.0f;
    if (theUnit.y != 0.0f) {
        float ground = sqrtf(theUnit.x * theUnit.x + theUnit.z * theUnit.z);
        lift = AngleOf(theUnit.y, ground);
    }
    yaw = turn;
    pitch = lift;
    roll = 0.0f;
}

// FUNCTION: GC471 0x005e0800
void Matrix::LookAt(const Vec3& eye, const Vec3& target, const Vec3& up)
{
    Vec3 back = eye;
    back -= target;
    back.Normalize();
    Vec3 part = up;
    part.Cross(back);
    part.Normalize();
    Vec3 topId = back;
    topId.Cross(part);
    topId.Normalize();
    m[0][0] = part.x;
    m[1][0] = part.y;
    m[2][0] = part.z;
    m[3][0] = 0.0f;
    m[0][1] = topId.x;
    m[1][1] = topId.y;
    m[2][1] = topId.z;
    m[3][1] = 0.0f;
    m[0][2] = back.x;
    m[1][2] = back.y;
    m[2][2] = back.z;
    m[3][2] = 0.0f;
    m[0][3] = 0.0f;
    m[1][3] = 0.0f;
    m[2][3] = 0.0f;
    m[3][3] = 1.0f;
    Matrix move;
    move.Translation(-eye.x, -eye.y, -eye.z);
    Multiply(move);
}

// FUNCTION: GC471 0x005e0950
void Matrix::RotateAbout(const Vec3& axis, float radians)
{
    Vec3 curUnit = axis;
    curUnit.Normalize();
    float theS = sin(radians);
    float cNow = cos(radians);
    float restNo = 1.0f - cNow;
    float x = curUnit.x;
    float y = curUnit.y;
    float z = curUnit.z;
    float xxId = x * x;
    float yyData = y * y;
    float zzNo = z * z;
    m[0][0] = restNo * xxId + cNow;
    m[1][0] = restNo * x * y - theS * z;
    m[2][0] = restNo * x * z + theS * y;
    m[3][0] = 0.0f;
    m[0][1] = restNo * x * y + theS * z;
    m[1][1] = restNo * yyData + cNow;
    m[2][1] = restNo * y * z - theS * x;
    m[3][1] = 0.0f;
    m[0][2] = restNo * x * z - theS * y;
    m[1][2] = restNo * y * z + theS * x;
    m[2][2] = restNo * zzNo + cNow;
    m[3][2] = 0.0f;
    m[0][3] = 0.0f;
    m[1][3] = 0.0f;
    m[2][3] = 0.0f;
    m[3][3] = 1.0f;
}

// FUNCTION: GC471 0x005e0ad0
void ViewPoint::SetUp(float degrees)
{
    Vec3 guideData;
    guideData.Place(0.0f, 1.0f, 0.0f);
    Vec3 aheadNo;
    aheadNo.Set(target);
    aheadNo -= eye;
    aheadNo.Normalize();
    float oneDx = abs(abs(aheadNo.x) - abs(guideData.x));
    float dyNo = abs(abs(aheadNo.y) - abs(guideData.y));
    float dz = abs(abs(aheadNo.z) - abs(guideData.z));
    float curSum = oneDx + dyNo + dz;
    if (curSum < 0.001f)
        guideData.Place(0.0f, 0.0f, 1.0f);
    Vec3 hand;
    hand.Set(aheadNo);
    hand.Cross(guideData);
    hand.Normalize();
    hand *= -1.0f;
    Vec3 topId;
    topId.Set(aheadNo);
    topId.Cross(hand);
    topId.Normalize();
    up.Set(topId);
    if (degrees != 0.0f) {
        Matrix turn;
        turn.Rotate(aheadNo, degrees);
        up.Transform(turn);
    }
}

// FUNCTION: GC471 0x005e0ca0
void Matrix::View(const ViewPoint& view)
{
    LookAt(view.eye, view.target, view.up);
}

// FUNCTION: GC471 0x005dfd80
void Matrix::Scaling(float x, float y, float z, float w)
{
    Identity();
    m[0][0] = x;
    m[1][1] = y;
    m[2][2] = z;
    m[3][3] = w;
}

// FUNCTION: GC471 0x005e0230
void Matrix::Stretch(float x, float y, float z, float w)
{
    if (x != 1.0f || y != 1.0f || z != 1.0f || w != 1.0f) {
        Matrix matrix;
        matrix.Scaling(x, y, z, w);
        Multiply(matrix);
    }
}

// FUNCTION: GC471 0x005e02a0
void Matrix::Move(float x, float y, float z)
{
    if (x != 0.0f || y != 0.0f || z != 0.0f) {
        Matrix matrix;
        matrix.Translation(x, y, z);
        Multiply(matrix);
    }
}

// FUNCTION: GC471 0x005e0cd0
void Matrix::Turn(const Vec3& axis, float degrees)
{
    if (degrees != 0.0f) {
        Matrix matrix;
        matrix.Rotate(axis, degrees);
        Multiply(matrix);
    }
}

// FUNCTION: GC471 0x005e0d10
void Matrix::TurnRadians(const Vec3& axis, float radians)
{
    if (radians != 0.0f) {
        Matrix matrix;
        matrix.RotateAbout(axis, radians);
        Multiply(matrix);
    }
}

// FUNCTION: GC471 0x005dedf0
int Color::Pack()
{
    int red = (int)(r * 255.0f);
    int green = (int)(g * 255.0f);
    int blue = (int)(b * 255.0f);
    int alpha = (int)(a * 255.0f);
    return red << 24 | green << 16 | blue << 8 | alpha;
}
