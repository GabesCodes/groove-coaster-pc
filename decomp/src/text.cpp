/**
 * @file
 * Text on the screen, and conversions of text and numbers.
 *
 * CFontTexture and CTextGW are the original names, the rest are working names.
 */
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <string>
#include <vector>
#include "text.h"
#include "common2d.h"
#include "game.h"

// FUNCTION: GC471 0x00631d80
void CFontTexture::Release()
{
    ready = false;
    if (texture) {
        texture->Release();
        texture = 0;
    }
}

// FUNCTION: GC471 0x00631dc0
void CFontTexture::Drop()
{
    Release();
}

// FUNCTION: GC471 0x00631de0
CFontTexture::~CFontTexture()
{
    Drop();
}

// FUNCTION: GC471 0x00631e00
CFontTexture::CFontTexture() : texture(0), height(0), width(0), size(0), ready(false), unknown18(0)
{
}

// FUNCTION: GC471 0x00440d50
IDirect3DTexture9* CFontTexture::Data()
{
    return texture;
}

// FUNCTION: GC471 0x004367f0
int CFontTexture::Height()
{
    return height;
}

// FUNCTION: GC471 0x00421b30
int CFontTexture::Width()
{
    return width;
}

// FUNCTION: GC471 0x00631e50
bool CFontTexture::Make(HWND window, IDirect3DDevice9* device, const wchar_t* text, const wchar_t* font, int charset, int newSize,
                        int weight, int outline, D3DCOLOR outlineColor, D3DCOLOR fillColor, int samples)
{
    Release();
    if (window && device && font && text) {
        if (samples <= 0) {
            samples = 1;
        }
        HDC screen = GetDC(window);
        if (screen) {
            HDC dc = CreateCompatibleDC(screen);
            if (dc) {
                LOGFONTW logFont;
                memset(&logFont, 0, sizeof(logFont));
                logFont.lfHeight = newSize * samples;
                logFont.lfCharSet = (BYTE)charset;
                logFont.lfWeight = weight;
                logFont.lfQuality = ANTIALIASED_QUALITY;
                swprintf(logFont.lfFaceName, 32, L"%s", font);
                HFONT newFont = CreateFontIndirectW(&logFont);
                if (newFont) {
                    HGDIOBJ origFont = SelectObject(dc, newFont);
                    int len = wcslen(text);
                    MAT2 straight = {{0, 1}, {0, 0}, {0, 0}, {0, 1}};
                    RECT canvasRect = {0, 0, 0, 0};
                    outline *= samples;
                    TEXTMETRICA fontSizes;
                    GetTextMetricsA(dc, &fontSizes);
                    canvasRect.bottom = (fontSizes.tmHeight + outline + samples - 1) / samples * samples;
                    std::vector<int> cellSizes(len, 0);
                    int j = 0;
                    while (j < len) {
                        UINT code = text[j];
                        GLYPHMETRICS glyph;
                        GetGlyphOutlineW(dc, code, GGO_METRICS, &glyph, 0, 0, &straight);
                        int step = (glyph.gmCellIncX + outline + samples - 1) / samples * samples;
                        canvasRect.right += step;
                        cellSizes.at(j) = step;
                        j++;
                    }

                    BITMAPINFO bigInfo;
                    memset(&bigInfo, 0, sizeof(bigInfo));
                    bigInfo.bmiHeader.biSize = sizeof(bigInfo.bmiHeader);
                    bigInfo.bmiHeader.biWidth = canvasRect.right;
                    bigInfo.bmiHeader.biHeight = -canvasRect.bottom;
                    bigInfo.bmiHeader.biPlanes = 1;
                    bigInfo.bmiHeader.biBitCount = 24;
                    BYTE* raw = 0;
                    HBITMAP bitmap = CreateDIBSection(0, &bigInfo, DIB_RGB_COLORS, (void**)&raw, 0, 0);
                    if (raw && bitmap) {
                        HGDIOBJ oldBitmap = SelectObject(dc, bitmap);
                        HBRUSH background = CreateSolidBrush(RGB(0, 0, 255));
                        if (background) {
                            FillRect(dc, &canvasRect, background);
                            HPEN linePen = CreatePen(PS_SOLID, outline, RGB(0, 255, 0));
                            HBRUSH brush = CreateSolidBrush(RGB(255, 0, 0));
                            if (linePen && brush) {
                                HGDIOBJ oldPen = SelectObject(dc, linePen);
                                HGDIOBJ oldBrush = SelectObject(dc, brush);
                                SetBkMode(dc, TRANSPARENT);
                                BeginPath(dc);
                                int drawX = 0;
                                int index = 0;
                                while (index < len) {
                                    TextOutW(dc, drawX, 0, text + index, 1);
                                    drawX += cellSizes.at(index);
                                    index++;
                                }
                                EndPath(dc);
                                StrokeAndFillPath(dc);
                                SelectObject(dc, oldBrush);
                                SelectObject(dc, oldPen);

                                int columnCount = canvasRect.right / samples;
                                int texHeight = canvasRect.bottom / samples;
                                unsigned perPixel = samples * samples;
                                device->CreateTexture(columnCount, texHeight, 1, 0, D3DFMT_A8R8G8B8, D3DPOOL_MANAGED, &texture, 0);
                                D3DLOCKED_RECT lock;
                                if (SUCCEEDED(texture->LockRect(0, &lock, 0, 0))) {
                                    D3DCOLOR* out = (D3DCOLOR*)lock.pBits;
                                    int pitch = (canvasRect.right * 3 + 3) / 4 * 4;
                                    unsigned lineA = (outlineColor >> 24) & 255;
                                    unsigned outR = (outlineColor >> 16) & 255;
                                    unsigned lineG = (outlineColor >> 8) & 255;
                                    unsigned outB = outlineColor & 255;
                                    unsigned mainA = (fillColor >> 24) & 255;
                                    unsigned glyphR = (fillColor >> 16) & 255;
                                    unsigned fillGreen = (fillColor >> 8) & 255;
                                    unsigned fillB = fillColor & 255;
                                    for (int row = 0; row < texHeight; row++) {
                                        for (int column = 0; column < columnCount; column++) {
#ifdef PORT_FILES                  // the original takes it that a texture row has no padding
                                            D3DCOLOR* pixel = out + column + row * (lock.Pitch / 4);
#else
                                            D3DCOLOR* pixel = out + column + row * columnCount;
#endif
                                            unsigned backSum = 0, edge = 0, fill = 0;
                                            for (int sy = 0; sy < samples; sy++) {
                                                for (int sx = 0; sx < samples; sx++) {
                                                    backSum += raw[(row * samples + sy) * pitch + (column * samples + sx) * 3];
                                                    edge += raw[(row * samples + sy) * pitch + (column * samples + sx) * 3 + 1];
                                                    fill += raw[(row * samples + sy) * pitch + (column * samples + sx) * 3 + 2];
                                                }
                                            }
                                            backSum /= perPixel;
                                            edge /= perPixel;
                                            fill /= perPixel;
                                            unsigned strength = 255 - backSum;
                                            if (strength < 255) {
                                                // Edge of the text: the outline fading out.
                                                unsigned r = outR;
                                                unsigned green = lineG;
                                                unsigned blue = outB;
                                                strength = (strength * lineA) >> 8;
                                                *pixel = (strength << 24) | (r << 16) | (green << 8) | blue;
                                            } else {
                                                unsigned r = ((outR * edge) >> 8) + ((glyphR * fill) >> 8);
                                                unsigned green = ((lineG * edge) >> 8) + ((fillGreen * fill) >> 8);
                                                unsigned blue = ((outB * edge) >> 8) + ((fillB * fill) >> 8);
                                                strength = ((lineA * edge) >> 8) + ((mainA * fill) >> 8);
                                                *pixel = (strength << 24) | (r << 16) | (green << 8) | blue;
                                            }
                                        }
                                    }
                                    texture->UnlockRect(0);
                                    height = texHeight;
                                    width = columnCount;
                                    size = newSize;
                                    unknown18 = 0;
                                    ready = true;
                                }
                                DeleteObject(brush);
                                DeleteObject(linePen);
                            }
                            DeleteObject(background);
                        }
                        SelectObject(dc, oldBitmap);
                        DeleteObject(bitmap);
                    }
                    SelectObject(dc, origFont);
                    DeleteObject(newFont);
                }
                DeleteDC(dc);
            }
            ReleaseDC(window, screen);
        }
        if (ready != true) {
            Release();
        }
    }
    return ready;
}

// GLOBAL: GC471 0x007da5f0 ?$S1@?1??SystemText@@YAPAVCTextGW@@XZ@4IA
// (made on the first call)
// GLOBAL: GC471 0x007da5f8 ?text@?1??SystemText@@YAPAVCTextGW@@XZ@4V2@A
// (the only one)
// EXTERN: GC471 0x006a9ec0 ??__Ftext@?1??SystemText@@YAPAVCTextGW@@XZ@YAXXZ
// (its destructor at exit)
// FUNCTION: GC471 0x00401000
CTextGW* SystemText()
{
    static CTextGW text;
    return &text;
}

// FUNCTION: GC471 0x0062eb70
void CTextGW::NewFrame()
{
    count = 0;
}

// FUNCTION: GC471 0x0062eb90
bool CTextGW::Rebuild()
{
    if (ready) {
        for (int i = 0; i < 32; i++) {
            if (texts[i]) {
                texts[i]->Release();
                texts[i] = 0;
            }
        }
        for (int j = 0; j < 32; j++) {
            if (texts[j] == 0) {
                texts[j] = CreateText(0, font->Data());
                texts[j]->SetText("");
            }
        }
        return true;
    }
    return false;
}

// FUNCTION: GC471 0x0062ec80
void CTextGW::Close()
{
    for (int i = 0; i < 32; i++) {
        if (texts[i]) {
            texts[i]->Release();
            texts[i] = 0;
        }
    }
    if (font) {
        font->Release();
        font = 0;
    }
    ready = false;
}

// FUNCTION: GC471 0x0062ed10
bool CTextGW::Load()
{
    if (ready) {
        return true;
    }
    if (font == 0) {
        font = OpenTextFont("data/font/Font.mtf");
        font->Load();
    } else if (font->Ready()) {
        for (int i = 0; i < 32; i++) {
            if (texts[i] == 0) {
                texts[i] = CreateText(0, font->Data());
                texts[i]->SetText("");
            }
        }
        ready = true;
        return true;
    }
    return false;
}

// FUNCTION: GC471 0x0062edf0
GWTextFont* CTextGW::Font()
{
    return font;
}

// FUNCTION: GC471 0x0062ee10
CTextGW::~CTextGW() throw()
{
}

// FUNCTION: GC471 0x0062ee30
CTextGW::CTextGW() throw() : ready(false), font(0), count(0)
{
    for (int i = 0; i < 32; i++) {
        texts[i] = 0;
    }
}

/**
 * An entry of the draw list that draws one GWText. 8 bytes.
 *
 * `drawlist.cpp` has the same struct and draws it.
 */
struct TextCall {
    /** Sets nothing. */
    // EXTERN: GC471 0x0063b1e0
    TextCall();
    /** Does nothing. */
    // EXTERN: GC471 0x0063b1d0
    ~TextCall();

    GWText* text;                  ///< The text to draw. It belongs to CTextGW.
    int unknown04;                 ///< Unknown. Never set, and the drawing does not read it.
};
/** Number of the draw list's kind of entry for a TextCall: 2. */
// FUNCTION: GC471 0x0040f250
static unsigned TextCallKind()
{
    return 2;
}

/**
 * Adds a text to the draw list.
 * @param list   The list of this frame.
 * @param depth  Order of drawing. Larger ones end up in front.
 * @param call   The entry. It is copied.
 * @callers CTextGW::Print()
 */
// FUNCTION: GC471 0x0040f260
void AddTextCall(DrawList* list, float depth, const TextCall& call)
{
    list->Add(TextCallKind(), depth, &call, sizeof(call));
}

// FUNCTION: GC471 0x0062ee90
void CTextGW::Print(const char* text, int x, int y, int width, int height, D3DCOLOR color, int align)
{
    if (!ready) {
        return;
    }
    if (count >= 32) {
        return;
    }
    int length = strlen(text);
    int right = length * width / 2 + x;
    TextRect rectNo;
    switch (align) {
    case ALIGN_LEFT:
        rectNo.left = (float)x;
        rectNo.right = (float)(right + 1);
        break;
    case ALIGN_CENTER:
        rectNo.left = (float)(x - right / 2);
        rectNo.right = (float)(x + right / 2 + 1);
        break;
    case ALIGN_RIGHT:
        rectNo.left = (float)(x - right - 1);
        rectNo.right = (float)x;
        break;
    }
    rectNo.top = (float)y;
    rectNo.bottom = (float)y + height;
    texts[count]->SetRect(rectNo);
    texts[count]->SetAlign(align);
    texts[count]->SetColor(color);
    texts[count]->SetWidth((float)width);
    texts[count]->SetHeight((float)height);
    texts[count]->SetText(text);

    TextCall call;
    DrawList* listNo;
    Lists()->Take(&listNo);
    call.text = texts[count];
    AddTextCall(listNo, 1500.0f, call);
    Lists()->Give(listNo);
    count++;
}

// FUNCTION: GC471 0x00633a50
void CopyText(const char* text, char* out, int size)
{
    if (text && out) {
        strcpy_s(out, size, text);
    }
}

// The code page is ignored: a plain copy.
// FUNCTION: GC471 0x00633a80
void ConvertText(const char* text, int codePage, char* out, int size)
{
    if (text && out) {
        strcpy_s(out, size, text);
    }
}

// A number with a comma every three digits, padded with zeros to `digits` when that is not 0.
// FUNCTION: GC471 0x00633ab0
void FormatNumber64(char* out, __int64 value, bool commas, int digits)
{
    char text[256];
    if (digits > 0) {
        char format[16];
        sprintf(format, "%%0%dlld", digits);
        sprintf(text, format, value);
    } else {
        sprintf(text, "%lld", value);
    }
    if (commas) {
        int length = strlen(text);
        std::string result;
        for (int i = 0; i < length; i++) {
            result += text[i];
            if ((length - 1 - i) % 3 == 0 && length - 1 - i != 0) {
                result += ',';
            }
        }
        strcpy(text, result.c_str());
    }
    int length = strlen(text);
    for (int i = 0; i < length; i++) {
        out[i] = text[i];
    }
    out[length] = 0;
}

// FUNCTION: GC471 0x00633d70
void FormatNumber(char* out, int value, bool commas, int digits)
{
    char text[256];
    if (digits > 0) {
        char format[16];
        sprintf(format, "%%0%dd", digits);
        sprintf(text, format, value);
    } else {
        sprintf(text, "%d", value);
    }
    if (commas) {
        int length = strlen(text);
        std::string result;
        for (int i = 0; i < length; i++) {
            result += text[i];
            if ((length - 1 - i) % 3 == 0 && length - 1 - i != 0) {
                result += ',';
            }
        }
        strcpy(text, result.c_str());
    }
    int length = strlen(text);
    for (int i = 0; i < length; i++) {
        out[i] = text[i];
    }
    out[length] = 0;
}

// Written by the compiler for the virtual destructors.
// FUNCTION: GC471 0x0040ba00 ??_GCFontTexture@@UAEPAXI@Z
// FUNCTION: GC471 0x0040f220 ??_GCTextGW@@UAEPAXI@Z

// A function in a header of the C library, in every file that calls it.
// FUNCTION: GC471 0x00631d40 _swprintf
