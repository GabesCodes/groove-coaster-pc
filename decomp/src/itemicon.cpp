/**
 * @file
 * Pictures of avatars, titles and other things inside a movie of the menus.
 *
 * A movie cannot name such a picture itself, because it depends on the player. So SetItemPicture() hangs an
 * EventHandler_DrawIcon on a clip of the movie, and that draws the picture whenever the clip is drawn. Only the start
 * screen does it this way, for the player's card. The other menus call DrawItem() themselves.
 */
#include <windows.h>
#include "flow.h"

/** Holds a saved set of Direct3D states and releases it at the end. The same class as in `reward.cpp`. */
class SavedStates {
public:
    /** Makes an empty holder. */
    SavedStates();
    /** Releases the states. */
    ~SavedStates();
    /** Place where Direct3D stores the new set. */
    IDirect3DStateBlock9** Out();
    /** The set, or NULL when there is none. */
    IDirect3DStateBlock9* Get();
    IDirect3DStateBlock9* block;   ///< The set, or NULL.
};

/**
 * Draws a small picture where a clip of a movie is. 12 bytes.
 *
 * SetItemPicture() makes one for a clip. The clip keeps it and calls the functions. The original name.
 */
class EventHandler_DrawIcon : public Anim::IEventHandler {
public:
    /**
     * Keeps what to draw.
     * @param newId    Id of the thing in its list.
     * @param newKind  Kind of picture, as for ItemTexture().
     */
    EventHandler_DrawIcon(int newId, int newKind);
    /**
     * Does nothing.
     * @param clip   Not used.
     * @param place  Not used.
     */
    virtual void OnBegin(Anim::Instance* clip, const Anim::DrawPlace* place);
    /**
     * Does nothing.
     * @param clip    Not used.
     * @param matrix  Not used.
     */
    virtual void OnMatrix(Anim::Instance* clip, const float* matrix);
    /**
     * Draws the picture with its center at the clip's position. Draws nothing for a clip that is fully transparent.
     *
     * Uses the clip's position and alpha, but not its size, angle or color.
     * @param clip   Not used.
     * @param place  Where the clip is, in pixels, and its alpha.
     * @effects Saves all Direct3D states and puts them back, because the movie player goes on drawing after this.
     * @quirk Never releases the two shaders that it gets from the device, so every picture drawn leaks a reference to
     *        each of them.
     */
    virtual void OnDraw(Anim::Instance* clip, const Anim::DrawPlace* place);
    /**
     * Deletes this object, because the clip goes away.
     * @param clip  Not used.
     */
    virtual void OnDrop(Anim::Instance* clip);

    int id;                        ///< +04 Id of the thing in its list.
    int kind;                      ///< +08 Kind of picture, 0 to 12, see ItemTexture().
};

// FUNCTION: GC471 0x005688e0
void EventHandler_DrawIcon::OnDrop(Anim::Instance* clip)
{
    delete this;
}

// FUNCTION: GC471 0x00568920
void EventHandler_DrawIcon::OnBegin(Anim::Instance* clip, const Anim::DrawPlace* place)
{
}

// FUNCTION: GC471 0x00568930
void EventHandler_DrawIcon::OnMatrix(Anim::Instance* clip, const float* matrix)
{
}

// FUNCTION: GC471 0x00568940
EventHandler_DrawIcon::EventHandler_DrawIcon(int newId, int newKind) : id(newId), kind(newKind)
{
}

// FUNCTION: GC471 0x00568980
Anim::IEventHandler* SetItemPicture(MoviePtr movie, const char* shape, int id, int kind)
{
    HookRef clip(movie.Get()->FindClip(shape));
    EventHandler_DrawIcon* icon = new EventHandler_DrawIcon(id, kind);
    clip.Get()->SetEventHandler(icon);
    return icon;
}

// FUNCTION: GC471 0x00568a60
void EventHandler_DrawIcon::OnDraw(Anim::Instance* clip, const Anim::DrawPlace* place)
{
    if (place->color[12] <= 0.0f) {
        return;
    }
    IDirect3DVertexShader9* vertexShaderId;
    IDirect3DPixelShader9* pixelShader;
    GetDevice()->GetVertexShader(&vertexShaderId);
    GetDevice()->GetPixelShader(&pixelShader);
    GetDevice()->SetVertexShader(NULL);
    GetDevice()->SetPixelShader(NULL);
    SavedStates statesNo;
    GetDevice()->CreateStateBlock(D3DSBT_ALL, statesNo.Out());
    Begin2D();
    DrawItem(id, place->matrix[12], place->matrix[13], kind, 1.0f, place->color[12]);
    End2D();
    if (statesNo.Get() != NULL) {
        statesNo.Get()->Apply();
    }
    GetDevice()->SetVertexShader(vertexShaderId);
    GetDevice()->SetPixelShader(pixelShader);
}

// Written by the compiler for the virtual destructor.
// FUNCTION: GC471 0x00445090 ??_GEventHandler_DrawIcon@@UAEPAXI@Z
// FUNCTION: GC471 0x0044d220 ??1EventHandler_DrawIcon@@UAE@XZ
