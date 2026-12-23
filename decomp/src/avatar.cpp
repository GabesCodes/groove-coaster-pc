/**
 * @file
 * Draws the avatars, the lights behind them, and models in general. See `avatar.h`.
 */
#include "avatar.h"
#include "view.h"

// GLOBAL: GC471 0x007f24fc
ModelRenderer* modelRenderer;

// GLOBAL: GC471 0x007f24f4
TexturedRenderer* texturedRenderer;

/**
 * Draws one batch of models and empties it.
 * @param index  Which of the four, see ModelRenderer::batches.
 * @callers DrawInstance(), FlushModels()
 */
// FUNCTION: GC471 0x005c8fa0
void FlushBatch(int index)
{
    ModelBatch* batch = &modelRenderer->batches[index];
    if (batch->vertices == NULL)
        return;
    GetDevice()->SetStreamSourceFreq(0, D3DSTREAMSOURCE_INDEXEDDATA | batch->used);
    GetDevice()->SetStreamSource(0, batch->vertices, 0, 12);
    GetDevice()->SetStreamSourceFreq(1, D3DSTREAMSOURCE_INSTANCEDATA | 1);
    GetDevice()->SetStreamSource(1, batch->instances, 0, sizeof(ModelInstance));
    GetDevice()->SetVertexDeclaration(modelRenderer->layout);
    GetDevice()->SetVertexShader(modelRenderer->batchShader);
    if (batch->indices != NULL)
        GetDevice()->SetIndices(batch->indices);
    switch (batch->kind) {
    case D3DPT_LINELIST:
        if (batch->indices != NULL)
            GetDevice()->DrawIndexedPrimitive(D3DPT_LINELIST, 0, 0, batch->count, 0, batch->count / 2);
        else
            GetDevice()->DrawPrimitive(D3DPT_LINELIST, 0, batch->count / 2);
        break;
    case D3DPT_TRIANGLELIST:
        if (batch->indices != NULL)
            GetDevice()->DrawIndexedPrimitive(D3DPT_TRIANGLELIST, 0, 0, batch->count, 0, batch->count / 3);
        else
            GetDevice()->DrawPrimitive(D3DPT_TRIANGLELIST, 0, batch->count / 3);
        break;
    }
    GetDevice()->SetStreamSource(0, NULL, 0, 0);
    GetDevice()->SetStreamSource(1, NULL, 0, 0);
    GetDevice()->SetStreamSourceFreq(0, 1);
    GetDevice()->SetStreamSourceFreq(1, 1);
    GetDevice()->SetVertexShader(NULL);
    GetDevice()->SetIndices(NULL);
    GetDevice()->SetVertexDeclaration(NULL);
    batch->vertices = NULL;
    batch->indices = NULL;
}

// FUNCTION: GC471 0x005c9b10
void FlushModels()
{
    for (unsigned i = 0; i < 4; i++) {
        ModelBatch* batch = &modelRenderer->batches[i];
        if (batch->vertices != NULL) {
            FlushBatch(i);
        }
    }
}

// FUNCTION: GC471 0x005c92a0
void DrawInstance(const D3DXMATRIX* world, IDirect3DVertexBuffer9* vertices, IDirect3DIndexBuffer9* indices,
                  unsigned count, const D3DCOLORVALUE* color, int kind)
{
    int best = 0;
    unsigned most = 0xFFFFFFFF;
    for (unsigned i = 0; i < 4; i++) {
        ModelBatch* batch = &modelRenderer->batches[i];
        if (batch->vertices == vertices && batch->kind == kind) {
            ModelInstance* data;
            batch->instances->Lock(batch->used * sizeof(ModelInstance), sizeof(ModelInstance), (void**)&data, 0);
            data->world = *world;
            *(D3DCOLORVALUE*)&data->color = *color;
            batch->instances->Unlock();
            batch->used++;
            if (batch->used >= 64)
                FlushBatch(i);
            return;
        }
        if (batch->vertices == NULL) {
            best = i;
            most = 0;
        } else if (most > batch->used) {
            best = i;
            most = batch->used;
        }
    }
    ModelBatch* batch = &modelRenderer->batches[best];
    if (batch->vertices != NULL)
        FlushBatch(best);
    batch->kind = kind;
    batch->vertices = vertices;
    batch->indices = indices;
    batch->used = 1;
    batch->count = count;
    ModelInstance* dataNo;
    batch->instances->Lock(0, sizeof(ModelInstance), (void**)&dataNo, 0);
    dataNo->world = *world;
    *(D3DCOLORVALUE*)&dataNo->color = *color;
    batch->instances->Unlock();
}

// FUNCTION: GC471 0x005c9480
void DrawIndexed(const D3DXMATRIX* world, IDirect3DVertexBuffer9* vertices, IDirect3DIndexBuffer9* indices,
               unsigned count, const Color* color, D3DPRIMITIVETYPE kind)
{
    D3DXHANDLE colorHandleData = modelRenderer->constants->GetConstantByName(NULL, "s_color");
    D3DXHANDLE worldHandle = modelRenderer->constants->GetConstantByName(NULL, "s_WVS");
    modelRenderer->constants->SetVector(GetDevice(), colorHandleData, (const D3DXVECTOR4*)color);
    modelRenderer->constants->SetMatrix(GetDevice(), worldHandle, world);
    GetDevice()->SetVertexShader(modelRenderer->shader);
    GetDevice()->SetPixelShader(modelRenderer->pixels);
    GetDevice()->SetStreamSource(0, vertices, 0, 12);
    if (indices != NULL)
        GetDevice()->SetIndices(indices);
    GetDevice()->SetFVF(D3DFVF_XYZ);
    switch (kind) {
    case D3DPT_LINELIST:
        if (indices != NULL)
            GetDevice()->DrawIndexedPrimitive(kind, 0, 0, count, 0, count / 2);
        else
            GetDevice()->DrawPrimitive(kind, 0, count / 2);
        break;
    case D3DPT_TRIANGLELIST:
        if (indices != NULL)
            GetDevice()->DrawIndexedPrimitive(kind, 0, 0, count, 0, count / 3);
        else
            GetDevice()->DrawPrimitive(kind, 0, count / 3);
        break;
    }
    GetDevice()->SetStreamSource(0, NULL, 0, 0);
    GetDevice()->SetPixelShader(NULL);
    GetDevice()->SetVertexShader(NULL);
    GetDevice()->SetIndices(NULL);
}

/**
 * Draws a mesh without texture and without indices, see DrawIndexed().
 * @param world     From the model to the screen.
 * @param vertices  The mesh, three floats each.
 * @param count     Number of vertices.
 * @param color     Color of the model.
 * @param kind      `D3DPT_LINELIST` or `D3DPT_TRIANGLELIST`. Others draw nothing.
 * @callers ModelPose::Draw()
 */
// FUNCTION: GC471 0x005c9720
void DrawPlain(const D3DXMATRIX* world, IDirect3DVertexBuffer9* vertices, unsigned count, const Color* color, D3DPRIMITIVETYPE kind)
{
    DrawIndexed(world, vertices, NULL, count, color, kind);
}

/**
 * Draws a mesh with a texture. Puts the device's old texture back.
 * @param world     From the model to the screen.
 * @param vertices  The mesh, five floats each: place, then place in the texture.
 * @param indices   Its indices, or NULL.
 * @param count     Number of indices, or of vertices without indices.
 * @param color     Color, multiplied with the texture.
 * @param texture   The texture. With NULL the device's present one is used.
 * @param kind      `D3DPT_LINELIST` or `D3DPT_TRIANGLELIST`. Others draw nothing.
 * @callers DrawTextured()
 */
// FUNCTION: GC471 0x005cac70
void DrawTexturedIndexed(const D3DXMATRIX* world, IDirect3DVertexBuffer9* vertices, IDirect3DIndexBuffer9* indices,
                  unsigned count, const Color* color, IDirect3DTexture9* texture, D3DPRIMITIVETYPE kind)
{
    D3DXHANDLE colorHandle = texturedRenderer->constants->GetConstantByName(NULL, "s_color");
    D3DXHANDLE tmpWorldHandle = texturedRenderer->constants->GetConstantByName(NULL, "s_WVS");
    texturedRenderer->constants->SetVector(GetDevice(), colorHandle, (const D3DXVECTOR4*)color);
    texturedRenderer->constants->SetMatrix(GetDevice(), tmpWorldHandle, world);
    GetDevice()->SetVertexShader(texturedRenderer->shader);
    GetDevice()->SetStreamSource(0, vertices, 0, 20);
    if (indices != NULL)
        GetDevice()->SetIndices(indices);
    IDirect3DBaseTexture9* before = NULL;
    if (texture != NULL) {
        GetDevice()->GetTexture(0, &before);
        GetDevice()->SetTexture(0, texture);
    }
    GetDevice()->SetFVF(D3DFVF_XYZ | D3DFVF_TEX1);
    switch (kind) {
    case D3DPT_LINELIST:
        if (indices != NULL)
            GetDevice()->DrawIndexedPrimitive(kind, 0, 0, count, 0, count / 2);
        else
            GetDevice()->DrawPrimitive(kind, 0, count / 2);
        break;
    case D3DPT_TRIANGLELIST:
        if (indices != NULL)
            GetDevice()->DrawIndexedPrimitive(kind, 0, 0, count, 0, count / 3);
        else
            GetDevice()->DrawPrimitive(kind, 0, count / 3);
        break;
    }
    GetDevice()->SetStreamSource(0, NULL, 0, 0);
    GetDevice()->SetVertexShader(NULL);
    GetDevice()->SetIndices(NULL);
    if (before != NULL) {
        GetDevice()->SetTexture(0, before);
        before->Release();
    }
}

/**
 * Draws a mesh with a texture and without indices, see DrawTexturedIndexed().
 * @param world     From the model to the screen.
 * @param vertices  The mesh, five floats each: place, then place in the texture.
 * @param count     Number of vertices.
 * @param color     Color, multiplied with the texture.
 * @param texture   The texture.
 * @param kind      `D3DPT_LINELIST` or `D3DPT_TRIANGLELIST`. Others draw nothing.
 * @callers ModelPose::Draw()
 */
// FUNCTION: GC471 0x005caf50
void DrawTextured(const D3DXMATRIX* world, IDirect3DVertexBuffer9* vertices, unsigned count, const Color* color,
                  IDirect3DTexture9* texture, D3DPRIMITIVETYPE kind)
{
    DrawTexturedIndexed(world, vertices, NULL, count, color, texture, kind);
}

// FUNCTION: GC471 0x005db810
IDirect3DTexture9* Model::TextureOf(int group, int mesh)
{
    MeshGroup* owner = &groups[group];
    MeshInfo* info = &owner->meshes[mesh];
    return info->texture >= 0 ? owner->textures[info->texture] : NULL;
}

// FUNCTION: GC471 0x005db870
int Model::Buffers(int group, int mesh, IDirect3DVertexBuffer9** vertices, IDirect3DIndexBuffer9** indices)
{
    MeshGroup* owner = &groups[group];
    MeshInfo* info = &owner->meshes[mesh];
    SharedBuffers* buffers = &shared[group];
    *vertices = buffers->vertices;
    *indices = buffers->indices[mesh];
    return info->count;
}

// FUNCTION: GC471 0x005db8d0
int Model::Instance(int group, IDirect3DVertexBuffer9** vertices, IDirect3DIndexBuffer9** indices)
{
    SharedBuffers* buffers = &shared[group];
    *vertices = buffers->vertices;
    *indices = buffers->lines;
    return buffers->lineCount;
}

// FUNCTION: GC471 0x005dd050
void ModelPose::Draw(const D3DXMATRIX* world)
{
    if (model == NULL)
        return;
    for (int i = 0; i < model->groupCount; i++) {
        MeshGroup* group = &model->groups[i];
        GroupBuffers* buffers = &groupBuffers[i];
        for (int jData = 0; jData < group->meshCount; jData++) {
            MeshInfo* meshData = &group->meshes[jData];
            int one = (int)buffers->points[jData];
            int two = (int)buffers->uvs[jData];
            switch (meshData->kind) {
            case 0:
                if (group->jointCount > 0) {
                    if (meshData->texture >= 0)
                        DrawTextured(world, buffers->vertices[jData], buffers->counts[jData], &color, model->TextureOf(i, jData), D3DPT_TRIANGLELIST);
                    else
                        DrawPlain(world, buffers->vertices[jData], buffers->counts[jData], &color, D3DPT_TRIANGLELIST);
                } else {
                    IDirect3DVertexBuffer9* vertices;
                    IDirect3DIndexBuffer9* indices;
                    int countNo = model->Buffers(i, jData, &vertices, &indices);
                    DrawInstance(world, vertices, indices, buffers->counts[jData], (const D3DCOLORVALUE*)&color, D3DPT_TRIANGLELIST);
                }
                break;
            case 1:
                DrawPlain(world, buffers->vertices[jData], buffers->counts[jData], &color, D3DPT_LINELIST);
                break;
            }
        }
    }
}

// FUNCTION: GC471 0x004384a0 ??0ItemData@@QAE@ABU0@@Z
// (written by the compiler)

/// Turns degrees into radians.
/// @param degrees  The angle.
/// @return The angle in radians.
/// @callers Avatar::Draw()
// FUNCTION: GC471 0x005d9090
static float Radians(float degrees)
{
    return degrees * 0.017453292519943295f;
}

// FUNCTION: GC471 0x005d9360
void Avatar::Draw(ItemData info, Matrix facing, Vec3 place, Vec3 from, float size, float red, float green, float blue,
                  float alpha, const D3DXMATRIX* view, const D3DXMATRIX* projection, float angle)
{
    float scale = info.size / 1000.0f;
    bool curFaces = info.look & LOOK_FACE_CAMERA ? true : false;
    bool followsId = info.look & LOOK_FOLLOW_PATH ? true : false;
    bool pMirrored = info.look & LOOK_MIRRORED ? true : false;
    bool myBackward = info.look & LOOK_BACKWARD ? true : false;
    bool upright = info.look & LOOK_UPRIGHT ? true : false;
    bool unusedNo = info.look & LOOK_40 ? true : false;
    if (kind == 0) {
        sprite.position.Place(place.x, place.y, place.z);
        sprite.scale.Place(scale * size, scale * size, 1.0f);
        sprite.color.Place(red, green, blue, alpha);
        spritesMirrored = pMirrored != 0;
        Vec3 axis;
        axis.Place(0.0f, 0.0f, 1.0f);
        facing.TurnRadians(axis, angle);
        sprite.Draw(curFaces ? &facing : NULL);
        spritesMirrored = false;
    } else if (kind == 1) {
        SetState(0, 1);
        SetState(9, 1);
        Matrix world;
        world.Translation(place.x, place.y, place.z);
        if (curFaces)
            world.Multiply(facing);
        Matrix turn;
        if (upright) {
            float yaw = Radians(0.0f);
            float pitch = Radians(90.0f);
            float rollNo = Radians(0.0f);
            Quaternion curSpin;
            curSpin.SetEuler(-pitch, yaw, rollNo);
            turn = curSpin.ToMatrix();
            world.Multiply(turn);
        }
        if (followsId) {
            Vec3 way = place;
            way -= from;
            way.Normalize();
            if (abs(way.x) < 0.001)
                way.x = 0.0f;
            if (abs(way.y) < 0.001)
                way.y = 0.0f;
            if (abs(way.z) < 0.001)
                way.z = 0.0f;
            Rotation headingNow;
            headingNow.FromDirection(way);
            float yaw = Radians(headingNow.yaw + (myBackward ? 180 : 0));
            float pitch = Radians(myBackward ? -headingNow.pitch : headingNow.pitch);
            float rollNo = Radians(0.0f);
            Quaternion curSpin;
            curSpin.SetEuler(-pitch, yaw, rollNo);
            turn = curSpin.ToMatrix();
            world.Multiply(turn);
        }
        turn.Scaling(scale * size, scale * size, scale * size, 1.0f);
        world.Multiply(turn);
        Vec3 axis;
        axis.Place(0.0f, 1.0f, 0.0f);
        world.TurnRadians(axis, angle);
        PushWorld(GetDevice());
        SetWorld(GetDevice(), (const D3DXMATRIX*)&world, 0);
        D3DXMATRIX newScreen;
        D3DXMatrixMultiply(&newScreen, (const D3DXMATRIX*)&world, view);
        D3DXMatrixMultiply(&newScreen, &newScreen, projection);
        model.color.Place(red, green, blue, alpha);
        model.Draw(&newScreen);
        PopWorld(GetDevice());
        SetState(0, 0);
        SetState(9, 0);
    }
}

/** How far each further player of a linked game is moved beside the path, for PlayerSpread(). */
// GLOBAL: GC471 0x007f25c0
Vec3 playerSpread = {1.05f, -0.1875f, -0.3f};    // set at startup by 00684430

// FUNCTION: GC471 0x00635e90
void PlayerSpread(int player, float* x, float* y, float* z)
{
    player = min(max(player, 0), 3);
    int apart = player - min(max(Options()->localPlayer, 0), 3);
    *x = apart * playerSpread.x;
    *y = apart * playerSpread.y;
    *z = apart * playerSpread.z;
}

// FUNCTION: GC471 0x00635f70
void HitColor(int player, int* red, int* green, int* blue)
{
    player = min(max(player, 0), 3);
    switch (player) {
    case 0:
        *red = (int)Display()->hitColor[0][0];
        *green = (int)Display()->hitColor[0][1];
        *blue = (int)Display()->hitColor[0][2];
        break;
    case 1:
        *red = (int)Display()->hitColor[1][0];
        *green = (int)Display()->hitColor[1][1];
        *blue = (int)Display()->hitColor[1][2];
        break;
    case 2:
        *red = (int)Display()->hitColor[2][0];
        *green = (int)Display()->hitColor[2][1];
        *blue = (int)Display()->hitColor[2][2];
        break;
    case 3:
        *red = (int)Display()->hitColor[3][0];
        *green = (int)Display()->hitColor[3][1];
        *blue = (int)Display()->hitColor[3][2];
        break;
    }
}

// FUNCTION: GC471 0x006360f0
void PlayerColor(int player, int* red, int* green, int* blue)
{
    player = min(max(player, 0), 3);
    switch (player) {
    case 0:
        *red = (int)Display()->playerColor[0][0];
        *green = (int)Display()->playerColor[0][1];
        *blue = (int)Display()->playerColor[0][2];
        break;
    case 1:
        *red = (int)Display()->playerColor[1][0];
        *green = (int)Display()->playerColor[1][1];
        *blue = (int)Display()->playerColor[1][2];
        break;
    case 2:
        *red = (int)Display()->playerColor[2][0];
        *green = (int)Display()->playerColor[2][1];
        *blue = (int)Display()->playerColor[2][2];
        break;
    case 3:
        *red = (int)Display()->playerColor[3][0];
        *green = (int)Display()->playerColor[3][1];
        *blue = (int)Display()->playerColor[3][2];
        break;
    }
}

// FUNCTION: GC471 0x00646240
void CTuneGameManager::DrawAvatar(unsigned player, int red, int green, int blue, float alpha, float size, const Vec3* place, const Vec3* from, float angle)
{
    if (player < 4) {
        ItemData* infoId = Avatars()->Find(PlayerOf(player)->AvatarId());
        int local = Options()->localPlayer;
        float rNo = red / 255.0f;
        float gNo = green / 255.0f;
        float b = blue / 255.0f;
        Vec3 at;
        at.x = place->x + spread[player].x;
        at.y = place->y + spread[player].y;
        at.z = place->z + spread[player].z;
        Vec3 thisLast;
        thisLast.x = from->x + spread[player].x;
        thisLast.y = from->y + spread[player].y;
        thisLast.z = from->z + spread[player].z;
        avatars[player].Draw(*infoId, facing, at, thisLast, size, rNo, gNo, b, alpha, (const D3DXMATRIX*)&camera, (const D3DXMATRIX*)&projection, angle);
    }
}

// FUNCTION: GC471 0x006463f0
void CTuneGameManager::DrawFeedback(unsigned player, int red, int green, int blue, int alpha)
{
    if (player < 4) {
        int result = Find(player)->Feedback();
        int startNo = Find(player)->FeedbackTime(false);
        int angle = Find(player)->FeedbackAngle();
        if (result >= 0) {
            int frames = result == 5 ? Sprites()->FrameCount(1, 41) : Sprites()->FrameCount(1, result + 29);
            if (startNo <= time && startNo + frames * step >= time) {
                Sprite* sprite = result == 5 ? effects[7] : effects[player * 5 + result + 93];
                if (sprite != NULL) {
                    Sprites()->Add(sprite);
                    sprite->frame = (int)((time - startNo) / step);
                    sprite->angle = (float)angle;
                    if (result == 4) {
                        sprite->color.r = red / 255.0f;
                        sprite->color.g = green / 255.0f;
                        sprite->color.b = blue / 255.0f;
                        sprite->color.a = alpha / 255.0f;
                    }
                    sprite->position.x = places[player].x + spread[player].x;
                    sprite->position.y = places[player].y + spread[player].y;
                    sprite->position.z = places[player].z + spread[player].z;
                    float size = 0.03f;
                    if (player != Options()->localPlayer)
                        size = Display()->otherSize * Display()->otherFeedbackSize * size;
                    sprite->scale.Place(size, size, 1.0f);
                }
            }
        }
    }
}

// FUNCTION: GC471 0x00646650
void CTuneGameManager::DrawTarget(unsigned player, int red, int green, int blue, int alpha)
{
    if (player < 4) {
        Sprite* sprite = effects[player + 89];
        if (sprite != NULL) {
            Sprites()->Add(sprite);
            sprite->frame = 0;
            sprite->color.r = red / 255.0f;
            sprite->color.g = green / 255.0f;
            sprite->color.b = blue / 255.0f;
            sprite->color.a = alpha / 255.0f;
            sprite->position.x = places[player].x + spread[player].x;
            sprite->position.y = places[player].y + spread[player].y;
            sprite->position.z = places[player].z + spread[player].z;
            float size = (beatRest * 0.5f + 0.5f) * 0.03f;
            if (player != Options()->localPlayer)
                size = Display()->otherSize * Display()->otherTargetSize * size;
            sprite->scale.Place(size, size, 1.0f);
        }
    }
}

// FUNCTION: GC471 0x005d9180
void Avatar::Advance(int unused, float part, bool animate, bool first)
{
    if (kind == 0) {
        part *= 2.0f;
        if (part > 1.0f)
            part -= 1.0f;
        sprite.frame = (int)(sprite.FrameCount() * part + 0.5f);
    } else if (kind == 1) {
        if (animate || first) {
            model.Update(part);
            model.Skin(0);
        }
    }
}
