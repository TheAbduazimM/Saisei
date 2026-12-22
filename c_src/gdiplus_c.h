/* Pure C declarations for the official Windows GDI+ Flat API (gdiplus.dll).
 * Microsoft's <gdiplusflat.h> wraps types in C++ namespaces; declaring the flat
 * C ABI directly gives us crisp anti-aliased vector rendering in pure C11 (/TC).
 */
#ifndef SAISEI_GDIPLUS_C_H
#define SAISEI_GDIPLUS_C_H

#include <windows.h>
#include <stdint.h>

typedef int GpStatus;
typedef uint32_t ARGB;
typedef float REAL;

typedef struct GpGraphics GpGraphics;
typedef struct GpBrush GpBrush;
typedef struct GpSolidFill GpSolidFill;
typedef struct GpPen GpPen;
typedef struct GpPath GpPath;
typedef struct GpFontFamily GpFontFamily;
typedef struct GpFont GpFont;
typedef struct GpStringFormat GpStringFormat;

typedef struct GdiplusStartupInputC {
    uint32_t GdiplusVersion;
    void *DebugEventCallback;
    BOOL SuppressBackgroundThread;
    BOOL SuppressExternalCodecs;
} GdiplusStartupInputC;

typedef struct GpRectF {
    REAL X;
    REAL Y;
    REAL Width;
    REAL Height;
} GpRectF;

typedef struct GpPointF {
    REAL X;
    REAL Y;
} GpPointF;

enum {
    SmoothingModeAntiAlias = 4,
    SmoothingModeHighQuality = 2,
    TextRenderingHintAntiAliasGridFit = 3,
    TextRenderingHintClearTypeGridFit = 5,
    PixelOffsetModeHighQuality = 2,
    UnitPixel = 2,
    FontStyleRegular = 0,
    FontStyleBold = 1,
    LineCapRound = 2,
    LineJoinRound = 2,
    StringAlignmentNear = 0,
    StringAlignmentCenter = 1,
    StringAlignmentFar = 2,
    StringTrimmingEllipsisCharacter = 3,
    StringFormatFlagsNoWrap = 0x00001000,
    FillModeAlternate = 0
};

static inline ARGB gdip_argb(uint8_t a, uint8_t r, uint8_t g, uint8_t b) {
    return ((ARGB)a << 24) | ((ARGB)r << 16) | ((ARGB)g << 8) | (ARGB)b;
}

static inline ARGB gdip_from_colorref(COLORREF c, uint8_t a) {
    return gdip_argb(a, GetRValue(c), GetGValue(c), GetBValue(c));
}

GpStatus WINAPI GdiplusStartup(ULONG_PTR *token, const GdiplusStartupInputC *input, void *output);
void WINAPI GdiplusShutdown(ULONG_PTR token);

GpStatus WINAPI GdipCreateFromHDC(HDC hdc, GpGraphics **graphics);
GpStatus WINAPI GdipDeleteGraphics(GpGraphics *graphics);
GpStatus WINAPI GdipGraphicsClear(GpGraphics *graphics, ARGB color);
GpStatus WINAPI GdipSetSmoothingMode(GpGraphics *graphics, int smoothingMode);
GpStatus WINAPI GdipSetTextRenderingHint(GpGraphics *graphics, int mode);
GpStatus WINAPI GdipSetPixelOffsetMode(GpGraphics *graphics, int mode);
GpStatus WINAPI GdipSetClipRect(GpGraphics *graphics, REAL x, REAL y, REAL w, REAL h, int combineMode);
GpStatus WINAPI GdipResetClip(GpGraphics *graphics);

GpStatus WINAPI GdipCreateSolidFill(ARGB color, GpSolidFill **brush);
GpStatus WINAPI GdipSetSolidFillColor(GpSolidFill *brush, ARGB color);
GpStatus WINAPI GdipDeleteBrush(GpBrush *brush);

GpStatus WINAPI GdipCreatePen1(ARGB color, REAL width, int unit, GpPen **pen);
GpStatus WINAPI GdipSetPenStartCap(GpPen *pen, int startCap);
GpStatus WINAPI GdipSetPenEndCap(GpPen *pen, int endCap);
GpStatus WINAPI GdipSetPenLineJoin(GpPen *pen, int lineJoin);
GpStatus WINAPI GdipDeletePen(GpPen *pen);

GpStatus WINAPI GdipCreatePath(int fillMode, GpPath **path);
GpStatus WINAPI GdipDeletePath(GpPath *path);
GpStatus WINAPI GdipAddPathArc(GpPath *path, REAL x, REAL y, REAL w, REAL h, REAL startAngle, REAL sweepAngle);
GpStatus WINAPI GdipAddPathLine(GpPath *path, REAL x1, REAL y1, REAL x2, REAL y2);
GpStatus WINAPI GdipAddPathPolygon(GpPath *path, const GpPointF *points, int count);
GpStatus WINAPI GdipClosePathFigure(GpPath *path);

GpStatus WINAPI GdipFillPath(GpGraphics *graphics, GpBrush *brush, GpPath *path);
GpStatus WINAPI GdipDrawPath(GpGraphics *graphics, GpPen *pen, GpPath *path);
GpStatus WINAPI GdipFillRectangle(GpGraphics *graphics, GpBrush *brush, REAL x, REAL y, REAL w, REAL h);
GpStatus WINAPI GdipDrawRectangle(GpGraphics *graphics, GpPen *pen, REAL x, REAL y, REAL w, REAL h);
GpStatus WINAPI GdipFillEllipse(GpGraphics *graphics, GpBrush *brush, REAL x, REAL y, REAL w, REAL h);
GpStatus WINAPI GdipDrawEllipse(GpGraphics *graphics, GpPen *pen, REAL x, REAL y, REAL w, REAL h);
GpStatus WINAPI GdipDrawLine(GpGraphics *graphics, GpPen *pen, REAL x1, REAL y1, REAL x2, REAL y2);
GpStatus WINAPI GdipDrawArc(GpGraphics *graphics, GpPen *pen, REAL x, REAL y, REAL w, REAL h, REAL startAngle, REAL sweepAngle);
GpStatus WINAPI GdipFillPolygon(GpGraphics *graphics, GpBrush *brush, const GpPointF *points, int count, int fillMode);

GpStatus WINAPI GdipCreateFontFamilyFromName(const wchar_t *name, void *fontCollection, GpFontFamily **fontFamily);
GpStatus WINAPI GdipDeleteFontFamily(GpFontFamily *fontFamily);
GpStatus WINAPI GdipCreateFont(const GpFontFamily *fontFamily, REAL emSize, int style, int unit, GpFont **font);
GpStatus WINAPI GdipDeleteFont(GpFont *font);

GpStatus WINAPI GdipCreateStringFormat(int formatAttributes, LANGID language, GpStringFormat **format);
GpStatus WINAPI GdipDeleteStringFormat(GpStringFormat *format);
GpStatus WINAPI GdipSetStringFormatAlign(GpStringFormat *format, int align);
GpStatus WINAPI GdipSetStringFormatLineAlign(GpStringFormat *format, int align);
GpStatus WINAPI GdipSetStringFormatTrimming(GpStringFormat *format, int trimming);

GpStatus WINAPI GdipDrawString(
    GpGraphics *graphics,
    const wchar_t *string,
    int length,
    const GpFont *font,
    const GpRectF *layoutRect,
    const GpStringFormat *stringFormat,
    const GpBrush *brush
);

GpStatus WINAPI GdipMeasureString(
    GpGraphics *graphics,
    const wchar_t *string,
    int length,
    const GpFont *font,
    const GpRectF *layoutRect,
    const GpStringFormat *stringFormat,
    GpRectF *boundingBox,
    int *codepointsFitted,
    int *linesFilled
);

/* Convenience helper: rounded rectangle path */
static inline GpPath *gdip_create_round_rect(REAL x, REAL y, REAL w, REAL h, REAL r) {
    GpPath *path = NULL;
    if (GdipCreatePath(FillModeAlternate, &path) != 0 || !path) return NULL;
    if (r <= 0.1f) {
        GdipAddPathLine(path, x, y, x + w, y);
        GdipAddPathLine(path, x + w, y, x + w, y + h);
        GdipAddPathLine(path, x + w, y + h, x, y + h);
        GdipClosePathFigure(path);
        return path;
    }
    REAL max_r = (w < h ? w : h) * 0.5f;
    if (r > max_r) r = max_r;
    REAL d = r * 2.0f;
    GdipAddPathArc(path, x, y, d, d, 180.0f, 90.0f);
    GdipAddPathArc(path, x + w - d, y, d, d, 270.0f, 90.0f);
    GdipAddPathArc(path, x + w - d, y + h - d, d, d, 0.0f, 90.0f);
    GdipAddPathArc(path, x, y + h - d, d, d, 90.0f, 90.0f);
    GdipClosePathFigure(path);
    return path;
}

static inline void gdip_fill_round_rect(GpGraphics *g, ARGB color, REAL x, REAL y, REAL w, REAL h, REAL r) {
    GpPath *path = gdip_create_round_rect(x, y, w, h, r);
    if (!path) return;
    GpSolidFill *br = NULL;
    if (GdipCreateSolidFill(color, &br) == 0 && br) {
        GdipFillPath(g, (GpBrush *)br, path);
        GdipDeleteBrush((GpBrush *)br);
    }
    GdipDeletePath(path);
}

static inline void gdip_draw_round_rect(GpGraphics *g, ARGB color, REAL pen_w, REAL x, REAL y, REAL w, REAL h, REAL r) {
    GpPath *path = gdip_create_round_rect(x, y, w, h, r);
    if (!path) return;
    GpPen *pen = NULL;
    if (GdipCreatePen1(color, pen_w, UnitPixel, &pen) == 0 && pen) {
        GdipDrawPath(g, pen, path);
        GdipDeletePen(pen);
    }
    GdipDeletePath(path);
}

#endif /* SAISEI_GDIPLUS_C_H */
