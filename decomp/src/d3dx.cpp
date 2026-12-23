// Inline helpers of the Direct3D 9 helper library (D3DX) that the game contains.
#include "d3dx.h"

// FUNCTION: GC471 0x0043bd20 ??0D3DXVECTOR3@@QAE@PBM@Z
D3DXVECTOR3::D3DXVECTOR3(const float* values)
{
    x = values[0];
    y = values[1];
    z = values[2];
}

// FUNCTION: GC471 0x0040c860 ??0D3DXVECTOR3@@QAE@MMM@Z
D3DXVECTOR3::D3DXVECTOR3(float newX, float newY, float newZ)
{
    x = newX;
    y = newY;
    z = newZ;
}

// FUNCTION: GC471 0x0043bb10
D3DXVECTOR3 D3DXVECTOR3::operator+(const D3DXVECTOR3& other) const
{
    return D3DXVECTOR3(x + other.x, y + other.y, z + other.z);
}

// FUNCTION: GC471 0x0043ba80
D3DXVECTOR3 D3DXVECTOR3::operator-(const D3DXVECTOR3& other) const
{
    return D3DXVECTOR3(x - other.x, y - other.y, z - other.z);
}

// FUNCTION: GC471 0x0043bad0
D3DXVECTOR3 D3DXVECTOR3::operator*(float by) const
{
    return D3DXVECTOR3(x * by, y * by, z * by);
}

// FUNCTION: GC471 0x0044cff0
D3DXVECTOR4::D3DXVECTOR4(float newX, float newY, float newZ, float newW)
{
    x = newX;
    y = newY;
    z = newZ;
    w = newW;
}

// FUNCTION: GC471 0x00425dc0
D3DXMATRIX* D3DXMatrixIdentity(D3DXMATRIX* out)
{
    out->m[0][1] = out->m[0][2] = out->m[0][3] =
    out->m[1][0] = out->m[1][2] = out->m[1][3] =
    out->m[2][0] = out->m[2][1] = out->m[2][3] =
    out->m[3][0] = out->m[3][1] = out->m[3][2] = 0.0f;
    out->m[0][0] = out->m[1][1] = out->m[2][2] = out->m[3][3] = 1.0f;
    return out;
}

// FUNCTION: GC471 0x0043bb80
D3DXVECTOR3* D3DXVec3Add(D3DXVECTOR3* out, const D3DXVECTOR3* a, const D3DXVECTOR3* b)
{
    out->x = a->x + b->x;
    out->y = a->y + b->y;
    out->z = a->z + b->z;
    return out;
}

// FUNCTION: GC471 0x0043bbc0
D3DXVECTOR3* D3DXVec3Scale(D3DXVECTOR3* out, const D3DXVECTOR3* v, float by)
{
    out->x = v->x * by;
    out->y = v->y * by;
    out->z = v->z * by;
    return out;
}

// FUNCTION: GC471 0x0043bc00
D3DXVECTOR3* D3DXVec3Cross(D3DXVECTOR3* out, const D3DXVECTOR3* a, const D3DXVECTOR3* b)
{
    D3DXVECTOR3 v;
    v.x = a->y * b->z - a->z * b->y;
    v.y = a->z * b->x - a->x * b->z;
    v.z = a->x * b->y - a->y * b->x;
    *out = v;
    return out;
}

// FUNCTION: GC471 0x0043bc80
D3DXVECTOR3* D3DXVec3Subtract(D3DXVECTOR3* out, const D3DXVECTOR3* a, const D3DXVECTOR3* b)
{
    out->x = a->x - b->x;
    out->y = a->y - b->y;
    out->z = a->z - b->z;
    return out;
}

// FUNCTION: GC471 0x0043bcc0
D3DXVECTOR3* D3DXVec3Lerp(D3DXVECTOR3* out, const D3DXVECTOR3* a, const D3DXVECTOR3* b, float part)
{
    out->x = a->x + part * (b->x - a->x);
    out->y = a->y + part * (b->y - a->y);
    out->z = a->z + part * (b->z - a->z);
    return out;
}
