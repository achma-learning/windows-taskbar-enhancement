/* tile.h — colours and the dark rounded tile behind the drawn tray icons. */
#pragma once
#include <windows.h>
#include <objidl.h>
#include <algorithm>
#include <gdiplus.h>
using namespace Gdiplus;

static inline Color C(COLORREF c) { return Color(255, GetRValue(c), GetGValue(c), GetBValue(c)); }
#define C_INK3   RGB(0x1D, 0x24, 0x30)
#define C_LINE2  RGB(0x33, 0x3D, 0x4D)
#define C_TADEL  RGB(0xE9, 0xE5, 0xDB)
#define C_DIM    RGB(0x81, 0x8C, 0x9E)
#define C_SAFF   RGB(0xE8, 0xA3, 0x3D)
#define C_VERD   RGB(0x4F, 0xB0, 0x9A)
#define C_TERRA  RGB(0xC9, 0x6A, 0x4E)

static inline void Tile(Graphics &g, float z, COLORREF border) {
    GraphicsPath p;
    float r = z * 0.22f, a = 0.5f, w = z - 1;
    p.AddArc(a, a, 2 * r, 2 * r, 180, 90);             p.AddArc(a + w - 2 * r, a, 2 * r, 2 * r, 270, 90);
    p.AddArc(a + w - 2 * r, a + w - 2 * r, 2 * r, 2 * r, 0, 90); p.AddArc(a, a + w - 2 * r, 2 * r, 2 * r, 90, 90);
    p.CloseFigure();
    SolidBrush b(C(C_INK3)); g.FillPath(&b, &p);
    Pen pen(C(border), z / 16); g.DrawPath(&pen, &p);
}
