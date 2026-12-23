/**
 * @file
 * The signs of a linked game: places, names, and passing. See SignSet in `signs.h`.
 */
#include "signs.h"
#include "judge.h"

// FUNCTION: GC471 0x0057adb0
void DrawShape(IDirect3DDevice9* device, int stride, DWORD format, D3DPRIMITIVETYPE kind, int count, const void* vertices, Texture* texture)
{
    device->SetFVF(format);
    int shapes;
    switch (kind) {
    case D3DPT_POINTLIST:
        shapes = count;
        break;
    case D3DPT_LINELIST:
        shapes = count / 2;
        break;
    case D3DPT_LINESTRIP:
        shapes = count - 1;
        break;
    case D3DPT_TRIANGLELIST:
        shapes = count / 3;
        break;
    case D3DPT_TRIANGLESTRIP:
        shapes = count - 2;
        break;
    case D3DPT_TRIANGLEFAN:
        shapes = count - 2;
        break;
    }
    if (texture != NULL)
        texture->Bind(device);
    device->DrawPrimitiveUP(kind, shapes, vertices, stride);
    if (texture != NULL)
        texture->Unbind(device);
}

// FUNCTION: GC471 0x005e1170
void SignSet::DrawPlace(IDirect3DDevice9* device, D3DXVECTOR3 place, float x, float y, int rank, float size)
{
    float left;
    float myTop;
    float rightNo;
    float curBottom;
    switch (rank) {
    case 0:
        left = 706.0f;
        myTop = 182.0f;
        rightNo = left + 48.0f;
        curBottom = myTop + 24.0f;
        break;
    case 1:
        left = 790.0f;
        myTop = 182.0f;
        rightNo = left + 48.0f;
        curBottom = myTop + 24.0f;
        break;
    case 2:
        left = 874.0f;
        myTop = 182.0f;
        rightNo = left + 48.0f;
        curBottom = myTop + 24.0f;
        break;
    case 3:
        left = 958.0f;
        myTop = 182.0f;
        rightNo = left + 48.0f;
        curBottom = myTop + 24.0f;
        break;
    default:
        left = 688.0f;
        myTop = 160.0f;
        rightNo = 730.0f;
        curBottom = 178.0f;
        break;
    }
    SignVertex corners[4] = {
        {-0.24f * size + x, 0.12f * size + y, 0.0f, -1, left / 1024.0f, myTop / 512.0f},
        {0.24f * size + x, 0.12f * size + y, 0.0f, -1, rightNo / 1024.0f, myTop / 512.0f},
        {-0.24f * size + x, -0.12f * size + y, 0.0f, -1, left / 1024.0f, curBottom / 512.0f},
        {0.24f * size + x, -0.12f * size + y, 0.0f, -1, rightNo / 1024.0f, curBottom / 512.0f},
    };
    D3DXMATRIX view;
    D3DXMATRIX myBefore;
    GetDevice()->GetTransform(D3DTS_VIEW, &view);
    GetDevice()->GetTransform(D3DTS_WORLD, &myBefore);
    D3DXMATRIX world;
    world._11 = view._11;
    world._12 = view._21;
    world._13 = view._31;
    world._14 = view._14;
    world._21 = view._12;
    world._22 = view._22;
    world._23 = view._32;
    world._24 = view._24;
    world._31 = view._13;
    world._32 = view._23;
    world._33 = view._33;
    world._34 = view._34;
    world._41 = place.x;
    world._42 = place.y;
    world._43 = place.z;
    world._44 = view._44;
    GetDevice()->SetTransform(D3DTS_WORLD, &world);
    DrawShape(device, sizeof(SignVertex), kSignFormat, D3DPT_TRIANGLESTRIP, 4, corners, &sheets[0]);
    GetDevice()->SetTransform(D3DTS_WORLD, &myBefore);
}

// FUNCTION: GC471 0x005e3b90
void SignSet::DrawName(IDirect3DDevice9* device, D3DXVECTOR3 place, float x, float y, int player, float size)
{
    float wide = names[player].Width() * 0.003f * Display()->nameSize;
    float high = names[player].Height() * 0.003f * Display()->nameSize;
    SignVertex corners[4] = {
        {-wide + x, high + y, 0.0f, -1, 0.0f, 0.0f},
        {wide + x, high + y, 0.0f, -1, 1.0f, 0.0f},
        {-wide + x, -high + y, 0.0f, -1, 0.0f, 1.0f},
        {wide + x, -high + y, 0.0f, -1, 1.0f, 1.0f},
    };
    D3DXMATRIX view;
    D3DXMATRIX before;
    GetDevice()->GetTransform(D3DTS_VIEW, &view);
    GetDevice()->GetTransform(D3DTS_WORLD, &before);
    D3DXMATRIX pWorld;
    pWorld._11 = view._11;
    pWorld._12 = view._21;
    pWorld._13 = view._31;
    pWorld._14 = view._14;
    pWorld._21 = view._12;
    pWorld._22 = view._22;
    pWorld._23 = view._32;
    pWorld._24 = view._24;
    pWorld._31 = view._13;
    pWorld._32 = view._23;
    pWorld._33 = view._33;
    pWorld._34 = view._34;
    pWorld._41 = place.x;
    pWorld._42 = place.y;
    pWorld._43 = place.z;
    pWorld._44 = view._44;
    GetDevice()->SetTransform(D3DTS_WORLD, &pWorld);
    DrawShape(device, sizeof(SignVertex), kSignFormat, D3DPT_TRIANGLESTRIP, 4, corners, &names[player]);
    GetDevice()->SetTransform(D3DTS_WORLD, &before);
}

// FUNCTION: GC471 0x005e2ed0
void SignSet::DrawPassed(IDirect3DDevice9* device, D3DXVECTOR3 place, float x, float y, int frame, float size)
{
    float base = 0.01f * Display()->signSize;
    float oneScale = 0.0f;
    float scale1Id = 0.0f;
    float scale2Data = 0.0f;
    int alpha = 0;
    int pAlpha1 = 0;
    int alpha2 = 0;
    float myRise = 0.0f;
    if (frame < 0) {
        return;
    } else if (frame < 10) {
        float part = frame / 10.0f;
        oneScale = 0.5f + part;
        alpha = (int)(255.0f * part);
        myRise = (1.0f - part) * -16.0f;
    } else if (frame < 15) {
        float part = (frame - 10) / 5.0f;
        oneScale = 1.0f + (1.0f - part) * 0.5f;
        alpha = 255;
    } else if (frame < 25) {
        float part = (frame - 15) / 10.0f;
        oneScale = 1.0f;
        scale1Id = 1.0f + (1.0f - part);
        alpha = 255;
        pAlpha1 = (int)(255.0f * part);
    } else if (frame < 35) {
        float part = (frame - 25) / 10.0f;
        oneScale = 1.0f;
        scale1Id = 1.0f;
        scale2Data = 1.0f + (1.0f - part);
        alpha = 255;
        pAlpha1 = 255;
        alpha2 = (int)(255.0f * part);
    } else if (frame < 40) {
        float part = (frame - 35) / 5.0f;
        oneScale = 1.0f;
        scale1Id = 1.0f;
        scale2Data = 1.0f;
        alpha = 255;
        pAlpha1 = 255;
        alpha2 = 255;
    } else if (frame < 50) {
        float part = (frame - 40) / 10.0f;
        oneScale = 1.0f;
        scale1Id = 1.0f;
        scale2Data = 1.0f;
        alpha = (int)((1.0f - part) * 255.0f);
        pAlpha1 = (int)((1.0f - part) * 255.0f);
        alpha2 = (int)((1.0f - part) * 255.0f);
        myRise = 16.0f * part;
    } else {
        return;
    }
    oneScale = oneScale * base;
    float left;
    float oneTop;
    float rightNo;
    float curBottom;
    left = 256.0f;
    oneTop = 320.0f;
    rightNo = 314.0f;
    curBottom = 392.0f;
    SignVertex firstValue[4] = {
        {-(rightNo - left) * oneScale + x, ((curBottom - oneTop) + myRise * 2.0f) * oneScale + y, 0.0f, D3DCOLOR_ARGB(alpha, 255, 255, 255), left / 1024.0f, oneTop / 512.0f},
        {(rightNo - left) * oneScale + x, ((curBottom - oneTop) + myRise * 2.0f) * oneScale + y, 0.0f, D3DCOLOR_ARGB(alpha, 255, 255, 255), rightNo / 1024.0f, oneTop / 512.0f},
        {-(rightNo - left) * oneScale + x, (-(curBottom - oneTop) + myRise * 2.0f) * oneScale + y, 0.0f, D3DCOLOR_ARGB(alpha, 255, 255, 255), left / 1024.0f, curBottom / 512.0f},
        {(rightNo - left) * oneScale + x, (-(curBottom - oneTop) + myRise * 2.0f) * oneScale + y, 0.0f, D3DCOLOR_ARGB(alpha, 255, 255, 255), rightNo / 1024.0f, curBottom / 512.0f},
    };
    left = 314.0f;
    oneTop = 320.0f;
    rightNo = 346.0f;
    curBottom = 352.0f;
    SignVertex thisSecond[4] = {
        {(-(rightNo - left) * scale1Id + -34.0f) * oneScale + x, ((curBottom - oneTop) * scale1Id - 52.0f + myRise * 2.0f) * oneScale + y, 0.0f, D3DCOLOR_ARGB(pAlpha1, 255, 255, 255), left / 1024.0f, oneTop / 512.0f},
        {((rightNo - left) * scale1Id + -34.0f) * oneScale + x, ((curBottom - oneTop) * scale1Id - 52.0f + myRise * 2.0f) * oneScale + y, 0.0f, D3DCOLOR_ARGB(pAlpha1, 255, 255, 255), rightNo / 1024.0f, oneTop / 512.0f},
        {(-(rightNo - left) * scale1Id + -34.0f) * oneScale + x, (-(curBottom - oneTop) * scale1Id - 52.0f + myRise * 2.0f) * oneScale + y, 0.0f, D3DCOLOR_ARGB(pAlpha1, 255, 255, 255), left / 1024.0f, curBottom / 512.0f},
        {((rightNo - left) * scale1Id + -34.0f) * oneScale + x, (-(curBottom - oneTop) * scale1Id - 52.0f + myRise * 2.0f) * oneScale + y, 0.0f, D3DCOLOR_ARGB(pAlpha1, 255, 255, 255), rightNo / 1024.0f, curBottom / 512.0f},
    };
    left = 314.0f;
    oneTop = 352.0f;
    rightNo = 346.0f;
    curBottom = 384.0f;
    SignVertex thirdData[4] = {
        {(-(rightNo - left) * scale2Data + 38.0f) * oneScale + x, ((curBottom - oneTop) * scale2Data - 52.0f + myRise * 2.0f) * oneScale + y, 0.0f, D3DCOLOR_ARGB(alpha2, 255, 255, 255), left / 1024.0f, oneTop / 512.0f},
        {((rightNo - left) * scale2Data + 38.0f) * oneScale + x, ((curBottom - oneTop) * scale2Data - 52.0f + myRise * 2.0f) * oneScale + y, 0.0f, D3DCOLOR_ARGB(alpha2, 255, 255, 255), rightNo / 1024.0f, oneTop / 512.0f},
        {(-(rightNo - left) * scale2Data + 38.0f) * oneScale + x, (-(curBottom - oneTop) * scale2Data - 52.0f + myRise * 2.0f) * oneScale + y, 0.0f, D3DCOLOR_ARGB(alpha2, 255, 255, 255), left / 1024.0f, curBottom / 512.0f},
        {((rightNo - left) * scale2Data + 38.0f) * oneScale + x, (-(curBottom - oneTop) * scale2Data - 52.0f + myRise * 2.0f) * oneScale + y, 0.0f, D3DCOLOR_ARGB(alpha2, 255, 255, 255), rightNo / 1024.0f, curBottom / 512.0f},
    };
    D3DXMATRIX view;
    D3DXMATRIX before;
    GetDevice()->GetTransform(D3DTS_VIEW, &view);
    GetDevice()->GetTransform(D3DTS_WORLD, &before);
    D3DXMATRIX pWorld;
    pWorld._11 = view._11;
    pWorld._12 = view._21;
    pWorld._13 = view._31;
    pWorld._14 = view._14;
    pWorld._21 = view._12;
    pWorld._22 = view._22;
    pWorld._23 = view._32;
    pWorld._24 = view._24;
    pWorld._31 = view._13;
    pWorld._32 = view._23;
    pWorld._33 = view._33;
    pWorld._34 = view._34;
    pWorld._41 = place.x;
    pWorld._42 = place.y;
    pWorld._43 = place.z;
    pWorld._44 = view._44;
    GetDevice()->SetTransform(D3DTS_WORLD, &pWorld);
    DrawShape(device, sizeof(SignVertex), kSignFormat, D3DPT_TRIANGLESTRIP, 4, firstValue, &sheets[0]);
    DrawShape(device, sizeof(SignVertex), kSignFormat, D3DPT_TRIANGLESTRIP, 4, thisSecond, &sheets[0]);
    DrawShape(device, sizeof(SignVertex), kSignFormat, D3DPT_TRIANGLESTRIP, 4, thirdData, &sheets[0]);
    GetDevice()->SetTransform(D3DTS_WORLD, &before);
}

// FUNCTION: GC471 0x005e25d0
void SignSet::DrawOvertaken(IDirect3DDevice9* device, D3DXVECTOR3 place, float x, float y, int frame, float size)
{
    float curBase = 0.01f * Display()->signSize;
    float oneScale = 0.0f;
    float scale1No = 0.0f;
    int alpha = 0;
    int alpha1No = 0;
    float riseId = 0.0f;
    float theDrop = 0.0f;
    if (frame < 0) {
        return;
    } else if (frame < 15) {
        float part = frame / 15.0f;
        oneScale = 1.0f + (1.0f - part) * 0.5f;
        alpha = (int)(255.0f * part);
        riseId = (1.0f - part) * 24.0f;
    } else if (frame < 25) {
        float part = (frame - 15) / 10.0f;
        oneScale = 1.0f;
        scale1No = 1.0f;
        alpha = 255;
        alpha1No = (int)(255.0f * part);
        theDrop = (1.0f - part) * 8.0f;
    } else if (frame < 35) {
        float part = (frame - 25) / 10.0f;
        oneScale = 1.0f;
        scale1No = 1.0f;
        alpha = 255;
        alpha1No = 255;
    } else if (frame < 50) {
        float part = (frame - 35) / 15.0f;
        oneScale = 1.0f;
        scale1No = 1.0f;
        alpha = (int)((1.0f - part) * 255.0f);
        alpha1No = (int)((1.0f - part) * 255.0f);
        riseId = -16.0f * part;
    } else {
        return;
    }
    oneScale = oneScale * curBase;
    float left;
    float oneTop;
    float rightNo;
    float curBottom;
    left = 346.0f;
    oneTop = 320.0f;
    rightNo = 404.0f;
    curBottom = 392.0f;
    SignVertex first2[4] = {
        {-(rightNo - left) * oneScale + x, ((curBottom - oneTop) + riseId * 2.0f) * oneScale + y, 0.0f, D3DCOLOR_ARGB(alpha, 255, 255, 255), left / 1024.0f, oneTop / 512.0f},
        {(rightNo - left) * oneScale + x, ((curBottom - oneTop) + riseId * 2.0f) * oneScale + y, 0.0f, D3DCOLOR_ARGB(alpha, 255, 255, 255), rightNo / 1024.0f, oneTop / 512.0f},
        {-(rightNo - left) * oneScale + x, (-(curBottom - oneTop) + riseId * 2.0f) * oneScale + y, 0.0f, D3DCOLOR_ARGB(alpha, 255, 255, 255), left / 1024.0f, curBottom / 512.0f},
        {(rightNo - left) * oneScale + x, (-(curBottom - oneTop) + riseId * 2.0f) * oneScale + y, 0.0f, D3DCOLOR_ARGB(alpha, 255, 255, 255), rightNo / 1024.0f, curBottom / 512.0f},
    };
    left = 404.0f;
    oneTop = 320.0f;
    rightNo = 502.0f;
    curBottom = 344.0f;
    SignVertex thisSecond[4] = {
        {(-(rightNo - left) * scale1No + 0.0f) * oneScale + x, ((curBottom - oneTop) * scale1No - -32.0f + riseId * 2.0f + theDrop * 2.0f) * oneScale + y, 0.0f, D3DCOLOR_ARGB(alpha1No, 255, 255, 255), left / 1024.0f, oneTop / 512.0f},
        {((rightNo - left) * scale1No + 0.0f) * oneScale + x, ((curBottom - oneTop) * scale1No - -32.0f + riseId * 2.0f + theDrop * 2.0f) * oneScale + y, 0.0f, D3DCOLOR_ARGB(alpha1No, 255, 255, 255), rightNo / 1024.0f, oneTop / 512.0f},
        {(-(rightNo - left) * scale1No + 0.0f) * oneScale + x, (-(curBottom - oneTop) * scale1No - -32.0f + riseId * 2.0f + theDrop * 2.0f) * oneScale + y, 0.0f, D3DCOLOR_ARGB(alpha1No, 255, 255, 255), left / 1024.0f, curBottom / 512.0f},
        {((rightNo - left) * scale1No + 0.0f) * oneScale + x, (-(curBottom - oneTop) * scale1No - -32.0f + riseId * 2.0f + theDrop * 2.0f) * oneScale + y, 0.0f, D3DCOLOR_ARGB(alpha1No, 255, 255, 255), rightNo / 1024.0f, curBottom / 512.0f},
    };
    D3DXMATRIX tmpView;
    D3DXMATRIX before;
    GetDevice()->GetTransform(D3DTS_VIEW, &tmpView);
    GetDevice()->GetTransform(D3DTS_WORLD, &before);
    D3DXMATRIX pWorld;
    pWorld._11 = tmpView._11;
    pWorld._12 = tmpView._21;
    pWorld._13 = tmpView._31;
    pWorld._14 = tmpView._14;
    pWorld._21 = tmpView._12;
    pWorld._22 = tmpView._22;
    pWorld._23 = tmpView._32;
    pWorld._24 = tmpView._24;
    pWorld._31 = tmpView._13;
    pWorld._32 = tmpView._23;
    pWorld._33 = tmpView._33;
    pWorld._34 = tmpView._34;
    pWorld._41 = place.x;
    pWorld._42 = place.y;
    pWorld._43 = place.z;
    pWorld._44 = tmpView._44;
    GetDevice()->SetTransform(D3DTS_WORLD, &pWorld);
    DrawShape(device, sizeof(SignVertex), kSignFormat, D3DPT_TRIANGLESTRIP, 4, first2, &sheets[0]);
    DrawShape(device, sizeof(SignVertex), kSignFormat, D3DPT_TRIANGLESTRIP, 4, thisSecond, &sheets[0]);
    GetDevice()->SetTransform(D3DTS_WORLD, &before);
}
