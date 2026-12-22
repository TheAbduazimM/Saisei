#include "ui_icons.h"

static GpPen *make_pen(ARGB color, REAL width) {
    GpPen *pen = NULL;
    if (GdipCreatePen1(color, width, UnitPixel, &pen) == 0 && pen) {
        GdipSetPenStartCap(pen, LineCapRound);
        GdipSetPenEndCap(pen, LineCapRound);
        GdipSetPenLineJoin(pen, LineJoinRound);
    }
    return pen;
}

void ui_draw_icon(GpGraphics *g, SaiseiIconId id, REAL cx, REAL cy, REAL size, ARGB color, ARGB alt_color) {
    REAL ox = cx - size * 0.5f;
    REAL oy = cy - size * 0.5f;
    REAL u = size / 24.0f;

    GpSolidFill *br = NULL;
    GdipCreateSolidFill(color, &br);
    GpPen *pen = make_pen(color, 1.65f * u);
    GpPen *thin = make_pen(color, 1.25f * u);

    #define PX(x) (ox + (x) * u)
    #define PY(y) (oy + (y) * u)

    switch (id) {
        case ICON_APP_LOGO: {
            gdip_fill_round_rect(g, color, PX(2.0f), PY(2.0f), 20.0f * u, 20.0f * u, 5.8f * u);
            GpPointF tri[3] = {
                {PX(9.3f), PY(7.2f)},
                {PX(17.0f), PY(12.0f)},
                {PX(9.3f), PY(16.8f)}
            };
            GpSolidFill *abr = NULL;
            if (GdipCreateSolidFill(alt_color, &abr) == 0 && abr) {
                GdipFillPolygon(g, (GpBrush *)abr, tri, 3, FillModeAlternate);
                GdipDeleteBrush((GpBrush *)abr);
            }
            break;
        }
        case ICON_PLAY: {
            GpPointF tri[3] = {
                {PX(7.2f), PY(5.0f)},
                {PX(19.2f), PY(12.0f)},
                {PX(7.2f), PY(19.0f)}
            };
            GdipFillPolygon(g, (GpBrush *)br, tri, 3, FillModeAlternate);
            break;
        }
        case ICON_PAUSE: {
            gdip_fill_round_rect(g, color, PX(6.5f), PY(5.2f), 3.8f * u, 13.6f * u, 1.4f * u);
            gdip_fill_round_rect(g, color, PX(13.7f), PY(5.2f), 3.8f * u, 13.6f * u, 1.4f * u);
            break;
        }
        case ICON_PREV: {
            gdip_fill_round_rect(g, color, PX(5.5f), PY(6.0f), 2.2f * u, 12.0f * u, 1.0f * u);
            GpPointF tri[3] = {
                {PX(18.0f), PY(6.2f)},
                {PX(9.0f), PY(12.0f)},
                {PX(18.0f), PY(17.8f)}
            };
            GdipFillPolygon(g, (GpBrush *)br, tri, 3, FillModeAlternate);
            break;
        }
        case ICON_NEXT: {
            gdip_fill_round_rect(g, color, PX(16.3f), PY(6.0f), 2.2f * u, 12.0f * u, 1.0f * u);
            GpPointF tri[3] = {
                {PX(6.0f), PY(6.2f)},
                {PX(15.0f), PY(12.0f)},
                {PX(6.0f), PY(17.8f)}
            };
            GdipFillPolygon(g, (GpBrush *)br, tri, 3, FillModeAlternate);
            break;
        }
        case ICON_SKIP_BACK: {
            GdipDrawArc(g, pen, PX(4.5f), PY(5.0f), 15.0f * u, 15.0f * u, -90.0f, 285.0f);
            GdipDrawLine(g, pen, PX(12.0f), PY(5.0f), PX(9.0f), PY(2.8f));
            GdipDrawLine(g, pen, PX(12.0f), PY(5.0f), PX(9.2f), PY(7.6f));
            GdipFillEllipse(g, (GpBrush *)br, PX(10.7f), PY(11.2f), 2.6f * u, 2.6f * u);
            break;
        }
        case ICON_SKIP_FWD: {
            GdipDrawArc(g, pen, PX(4.5f), PY(5.0f), 15.0f * u, 15.0f * u, -90.0f, -285.0f);
            GdipDrawLine(g, pen, PX(12.0f), PY(5.0f), PX(15.0f), PY(2.8f));
            GdipDrawLine(g, pen, PX(12.0f), PY(5.0f), PX(14.8f), PY(7.6f));
            GdipFillEllipse(g, (GpBrush *)br, PX(10.7f), PY(11.2f), 2.6f * u, 2.6f * u);
            break;
        }
        case ICON_VOL_HIGH:
        case ICON_VOL_LOW:
        case ICON_VOL_MUTE: {
            GpPointF spk[6] = {
                {PX(4.0f), PY(9.5f)}, {PX(7.8f), PY(9.5f)}, {PX(12.2f), PY(5.8f)},
                {PX(12.2f), PY(18.2f)}, {PX(7.8f), PY(14.5f)}, {PX(4.0f), PY(14.5f)}
            };
            GdipFillPolygon(g, (GpBrush *)br, spk, 6, FillModeAlternate);
            if (id == ICON_VOL_MUTE) {
                GdipDrawLine(g, pen, PX(15.2f), PY(9.2f), PX(20.2f), PY(14.8f));
                GdipDrawLine(g, pen, PX(20.2f), PY(9.2f), PX(15.2f), PY(14.8f));
            } else if (id == ICON_VOL_LOW) {
                GdipDrawArc(g, pen, PX(11.5f), PY(8.2f), 6.2f * u, 7.6f * u, -45.0f, 90.0f);
            } else {
                GdipDrawArc(g, pen, PX(11.2f), PY(8.2f), 6.2f * u, 7.6f * u, -45.0f, 90.0f);
                GdipDrawArc(g, pen, PX(10.8f), PY(5.4f), 10.2f * u, 13.2f * u, -45.0f, 90.0f);
            }
            break;
        }
        case ICON_SHUFFLE: {
            GdipDrawLine(g, pen, PX(4.5f), PY(7.5f), PX(9.0f), PY(7.5f));
            GdipDrawLine(g, pen, PX(9.0f), PY(7.5f), PX(15.0f), PY(16.5f));
            GdipDrawLine(g, pen, PX(15.0f), PY(16.5f), PX(19.0f), PY(16.5f));
            GdipDrawLine(g, pen, PX(4.5f), PY(16.5f), PX(9.0f), PY(16.5f));
            GdipDrawLine(g, pen, PX(9.0f), PY(16.5f), PX(15.0f), PY(7.5f));
            GdipDrawLine(g, pen, PX(15.0f), PY(7.5f), PX(19.0f), PY(7.5f));
            GdipDrawLine(g, pen, PX(16.8f), PY(5.4f), PX(19.2f), PY(7.5f));
            GdipDrawLine(g, pen, PX(16.8f), PY(9.6f), PX(19.2f), PY(7.5f));
            GdipDrawLine(g, pen, PX(16.8f), PY(14.4f), PX(19.2f), PY(16.5f));
            GdipDrawLine(g, pen, PX(16.8f), PY(18.6f), PX(19.2f), PY(16.5f));
            break;
        }
        case ICON_REPEAT: {
            GdipDrawLine(g, pen, PX(5.0f), PY(8.0f), PX(17.5f), PY(8.0f));
            GdipDrawLine(g, pen, PX(15.0f), PY(5.2f), PX(18.0f), PY(8.0f));
            GdipDrawLine(g, pen, PX(15.0f), PY(10.8f), PX(18.0f), PY(8.0f));
            GdipDrawLine(g, pen, PX(19.0f), PY(16.0f), PX(6.5f), PY(16.0f));
            GdipDrawLine(g, pen, PX(9.0f), PY(13.2f), PX(6.0f), PY(16.0f));
            GdipDrawLine(g, pen, PX(9.0f), PY(18.8f), PX(6.0f), PY(16.0f));
            break;
        }
        case ICON_REPEAT_ONE: {
            GdipDrawLine(g, pen, PX(5.0f), PY(8.0f), PX(17.5f), PY(8.0f));
            GdipDrawLine(g, pen, PX(15.0f), PY(5.5f), PX(17.8f), PY(8.0f));
            GdipDrawLine(g, pen, PX(19.0f), PY(16.0f), PX(6.5f), PY(16.0f));
            GdipDrawLine(g, pen, PX(9.0f), PY(18.5f), PX(6.2f), PY(16.0f));
            GdipDrawLine(g, pen, PX(12.2f), PY(10.2f), PX(12.2f), PY(14.0f));
            break;
        }
        case ICON_SUBTITLES: {
            gdip_draw_round_rect(g, color, 1.65f * u, PX(3.5f), PY(5.5f), 17.0f * u, 13.0f * u, 2.5f * u);
            GdipDrawLine(g, pen, PX(7.0f), PY(13.0f), PX(12.0f), PY(13.0f));
            GdipDrawLine(g, pen, PX(14.5f), PY(13.0f), PX(17.0f), PY(13.0f));
            GdipDrawLine(g, pen, PX(7.0f), PY(15.8f), PX(10.0f), PY(15.8f));
            GdipDrawLine(g, pen, PX(12.2f), PY(15.8f), PX(17.0f), PY(15.8f));
            break;
        }
        case ICON_AUDIO: {
            GdipDrawArc(g, pen, PX(5.0f), PY(5.0f), 14.0f * u, 13.0f * u, 180.0f, 180.0f);
            gdip_draw_round_rect(g, color, 1.65f * u, PX(4.2f), PY(12.0f), 3.3f * u, 6.2f * u, 1.4f * u);
            gdip_draw_round_rect(g, color, 1.65f * u, PX(16.5f), PY(12.0f), 3.3f * u, 6.2f * u, 1.4f * u);
            break;
        }
        case ICON_PLAYLIST: {
            GdipDrawLine(g, pen, PX(4.5f), PY(6.5f), PX(19.5f), PY(6.5f));
            GdipDrawLine(g, pen, PX(4.5f), PY(11.5f), PX(19.5f), PY(11.5f));
            GdipDrawLine(g, pen, PX(4.5f), PY(16.5f), PX(13.0f), PY(16.5f));
            GpPointF tri[3] = {
                {PX(15.8f), PY(14.3f)}, {PX(20.0f), PY(16.8f)}, {PX(15.8f), PY(19.3f)}
            };
            GdipFillPolygon(g, (GpBrush *)br, tri, 3, FillModeAlternate);
            break;
        }
        case ICON_MINI: {
            gdip_draw_round_rect(g, color, 1.65f * u, PX(3.5f), PY(5.0f), 17.0f * u, 14.0f * u, 2.2f * u);
            gdip_fill_round_rect(g, color, PX(11.5f), PY(11.2f), 6.8f * u, 5.5f * u, 1.2f * u);
            break;
        }
        case ICON_MORE: {
            GdipFillEllipse(g, (GpBrush *)br, PX(4.6f), PY(10.6f), 2.8f * u, 2.8f * u);
            GdipFillEllipse(g, (GpBrush *)br, PX(10.6f), PY(10.6f), 2.8f * u, 2.8f * u);
            GdipFillEllipse(g, (GpBrush *)br, PX(16.6f), PY(10.6f), 2.8f * u, 2.8f * u);
            break;
        }
        case ICON_FULLSCREEN: {
            GdipDrawLine(g, pen, PX(4.5f), PY(9.0f), PX(4.5f), PY(4.5f));
            GdipDrawLine(g, pen, PX(4.5f), PY(4.5f), PX(9.0f), PY(4.5f));
            GdipDrawLine(g, pen, PX(15.0f), PY(4.5f), PX(19.5f), PY(4.5f));
            GdipDrawLine(g, pen, PX(19.5f), PY(4.5f), PX(19.5f), PY(9.0f));
            GdipDrawLine(g, pen, PX(4.5f), PY(15.0f), PX(4.5f), PY(19.5f));
            GdipDrawLine(g, pen, PX(4.5f), PY(19.5f), PX(9.0f), PY(19.5f));
            GdipDrawLine(g, pen, PX(15.0f), PY(19.5f), PX(19.5f), PY(19.5f));
            GdipDrawLine(g, pen, PX(19.5f), PY(19.5f), PX(19.5f), PY(15.0f));
            break;
        }
        case ICON_FULLSCREEN_EXIT: {
            GdipDrawLine(g, pen, PX(9.0f), PY(4.5f), PX(9.0f), PY(9.0f));
            GdipDrawLine(g, pen, PX(9.0f), PY(9.0f), PX(4.5f), PY(9.0f));
            GdipDrawLine(g, pen, PX(15.0f), PY(4.5f), PX(15.0f), PY(9.0f));
            GdipDrawLine(g, pen, PX(15.0f), PY(9.0f), PX(19.5f), PY(9.0f));
            GdipDrawLine(g, pen, PX(9.0f), PY(19.5f), PX(9.0f), PY(15.0f));
            GdipDrawLine(g, pen, PX(9.0f), PY(15.0f), PX(4.5f), PY(15.0f));
            GdipDrawLine(g, pen, PX(15.0f), PY(19.5f), PX(15.0f), PY(15.0f));
            GdipDrawLine(g, pen, PX(15.0f), PY(15.0f), PX(19.5f), PY(15.0f));
            break;
        }
        case ICON_OPEN_FILE: {
            GpPath *fp = NULL;
            if (GdipCreatePath(FillModeAlternate, &fp) == 0 && fp) {
                GdipAddPathLine(fp, PX(4.0f), PY(7.0f), PX(9.5f), PY(7.0f));
                GdipAddPathLine(fp, PX(9.5f), PY(7.0f), PX(11.3f), PY(9.2f));
                GdipAddPathLine(fp, PX(11.3f), PY(9.2f), PX(20.0f), PY(9.2f));
                GdipAddPathLine(fp, PX(20.0f), PY(9.2f), PX(20.0f), PY(18.2f));
                GdipAddPathLine(fp, PX(20.0f), PY(18.2f), PX(4.0f), PY(18.2f));
                GdipClosePathFigure(fp);
                GdipDrawPath(g, pen, fp);
                GdipDeletePath(fp);
            }
            break;
        }
        case ICON_STREAM: {
            GdipDrawEllipse(g, pen, PX(4.2f), PY(4.2f), 15.6f * u, 15.6f * u);
            GdipDrawEllipse(g, pen, PX(8.4f), PY(4.2f), 7.2f * u, 15.6f * u);
            GdipDrawLine(g, pen, PX(4.5f), PY(12.0f), PX(19.5f), PY(12.0f));
            break;
        }
        case ICON_PIN: {
            GdipDrawLine(g, pen, PX(8.0f), PY(6.0f), PX(16.0f), PY(6.0f));
            GdipDrawLine(g, pen, PX(9.5f), PY(6.0f), PX(9.0f), PY(12.5f));
            GdipDrawLine(g, pen, PX(14.5f), PY(6.0f), PX(15.0f), PY(12.5f));
            GdipDrawLine(g, pen, PX(7.0f), PY(12.5f), PX(17.0f), PY(12.5f));
            GdipDrawLine(g, pen, PX(12.0f), PY(12.5f), PX(12.0f), PY(19.2f));
            break;
        }
        case ICON_SUN: {
            GdipDrawEllipse(g, pen, PX(8.0f), PY(8.0f), 8.0f * u, 8.0f * u);
            GdipDrawLine(g, pen, PX(12.0f), PY(3.5f), PX(12.0f), PY(5.5f));
            GdipDrawLine(g, pen, PX(12.0f), PY(18.5f), PX(12.0f), PY(20.5f));
            GdipDrawLine(g, pen, PX(3.5f), PY(12.0f), PX(5.5f), PY(12.0f));
            GdipDrawLine(g, pen, PX(18.5f), PY(12.0f), PX(20.5f), PY(12.0f));
            GdipDrawLine(g, pen, PX(6.0f), PY(6.0f), PX(7.4f), PY(7.4f));
            GdipDrawLine(g, pen, PX(16.6f), PY(16.6f), PX(18.0f), PY(18.0f));
            GdipDrawLine(g, pen, PX(18.0f), PY(6.0f), PX(16.6f), PY(7.4f));
            GdipDrawLine(g, pen, PX(7.4f), PY(16.6f), PX(6.0f), PY(18.0f));
            break;
        }
        case ICON_MOON: {
            GdipDrawArc(g, pen, PX(5.5f), PY(5.0f), 13.5f * u, 13.5f * u, 40.0f, 250.0f);
            GdipDrawArc(g, pen, PX(9.5f), PY(5.0f), 9.5f * u, 9.5f * u, 110.0f, -150.0f);
            break;
        }
        case ICON_ADD: {
            GdipDrawLine(g, pen, PX(12.0f), PY(5.2f), PX(12.0f), PY(18.8f));
            GdipDrawLine(g, pen, PX(5.2f), PY(12.0f), PX(18.8f), PY(12.0f));
            break;
        }
        case ICON_TRASH: {
            GdipDrawLine(g, pen, PX(5.5f), PY(7.2f), PX(18.5f), PY(7.2f));
            GdipDrawLine(g, pen, PX(9.5f), PY(4.8f), PX(14.5f), PY(4.8f));
            gdip_draw_round_rect(g, color, 1.55f * u, PX(6.8f), PY(7.2f), 10.4f * u, 12.2f * u, 1.5f * u);
            GdipDrawLine(g, pen, PX(10.2f), PY(10.5f), PX(10.2f), PY(16.2f));
            GdipDrawLine(g, pen, PX(13.8f), PY(10.5f), PX(13.8f), PY(16.2f));
            break;
        }
        case ICON_WIN_MIN: {
            GdipDrawLine(g, thin, PX(6.5f), PY(12.0f), PX(17.5f), PY(12.0f));
            break;
        }
        case ICON_WIN_MAX: {
            gdip_draw_round_rect(g, color, 1.25f * u, PX(6.8f), PY(6.8f), 10.4f * u, 10.4f * u, 1.2f * u);
            break;
        }
        case ICON_WIN_RESTORE: {
            gdip_draw_round_rect(g, color, 1.25f * u, PX(6.0f), PY(8.4f), 9.2f * u, 9.2f * u, 1.0f * u);
            GdipDrawLine(g, thin, PX(8.8f), PY(8.4f), PX(8.8f), PY(6.2f));
            GdipDrawLine(g, thin, PX(8.8f), PY(6.2f), PX(17.6f), PY(6.2f));
            GdipDrawLine(g, thin, PX(17.6f), PY(6.2f), PX(17.6f), PY(15.0f));
            GdipDrawLine(g, thin, PX(17.6f), PY(15.0f), PX(15.2f), PY(15.0f));
            break;
        }
        case ICON_WIN_CLOSE: {
            GdipDrawLine(g, thin, PX(7.0f), PY(7.0f), PX(17.0f), PY(17.0f));
            GdipDrawLine(g, thin, PX(17.0f), PY(7.0f), PX(7.0f), PY(17.0f));
            break;
        }
    }

    #undef PX
    #undef PY

    if (br) GdipDeleteBrush((GpBrush *)br);
    if (pen) GdipDeletePen(pen);
    if (thin) GdipDeletePen(thin);
}
