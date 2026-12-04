#ifndef ZOOMMATH_H
#define ZOOMMATH_H

// Zoom arithmetic modelled on Eye of GNOME (eog-scroll-view.c), kept free of widgets so it
// can be unit tested.
//
// A zoom level is absolute: 1.0 shows one image pixel per logical (device-independent)
// screen pixel, the same as eog and as qView's "Original Size".

#include <QSize>
#include <QString>
#include <QSizeF>
#include <QtGlobal>
#include <cmath>

namespace QVZoom {

// Range eog allows (EOG_SCROLL_VIEW_MIN_ZOOM_FACTOR / MAX_ZOOM_FACTOR): 2% to 2000%.
constexpr qreal minZoom = 0.02;
constexpr qreal maxZoom = 20.0;

// The zoom as eog's zoom entry shows it: floor (zoom * 100 + 0.5), then "%".
inline QString formatPercent(qreal zoom)
{
    return QString::number(static_cast<int>(std::floor(zoom * 100.0 + 0.5))) + '%';
}

// Reads what was typed in the zoom field. Returns false to put the current value back.
// As eog_zoom_entry_activate_cb: a number (g_strtod, so '.' or the locale's ',' as decimal
// separator), then optional spaces, then nothing or a '%' with anything after it. No number
// before the '%' reads as 0. The result is clamped to eog's range, as its set_zoom does.
inline bool parsePercent(const QString &text, qreal *zoom)
{
    if (text.trimmed().isEmpty())
        return false;
    int i = 0;
    while (i < text.size() && text.at(i).isSpace())
        i++;
    const int start = i;
    if (i < text.size() && (text.at(i) == '+' || text.at(i) == '-'))
        i++;
    bool digits = false;
    bool separator = false;
    while (i < text.size()) {
        const QChar c = text.at(i);
        if (c.isDigit()) {
            digits = true;
        } else if ((c == '.' || c == ',') && !separator) {
            separator = true;
        } else {
            break;
        }
        i++;
    }
    qreal value = 0;
    if (digits) {
        QString number = text.mid(start, i - start);
        number.replace(',', '.');
        bool ok = false;
        value = number.toDouble(&ok);
        if (!ok)
            return false;
    } else {
        i = 0; // like strtod with no conversion: the rest is the whole text
    }
    while (i < text.size() && text.at(i).isSpace())
        i++;
    if (i < text.size() && text.at(i) != '%')
        return false;
    *zoom = qBound(minZoom, value / 100.0, maxZoom);
    return true;
}

// Default zoom step per wheel notch or key press (eog's IMAGE_VIEW_ZOOM_MULTIPLIER).
constexpr qreal defaultStepMultiplier = 1.05;

// Each step changes the shown percentage by at least this much (eog: zoom + 0.01).
constexpr qreal minimumVisibleStep = 0.01;

// Fraction of the view the fitted image may use on its limiting side. eog's fit has no
// margin (zoom_fit_scale in zoom.c), so this is 1.0. The small border eog shows on first
// display comes from its window size instead: see eogWindowSlack in mainwindow.cpp.
constexpr qreal fitMargin = 1.0;

// Below this difference two zoom levels are treated as equal (eog's DOUBLE_EQUAL).
constexpr qreal epsilon = 1e-6;

// eog's preferred_zoom_levels, used by the Ctrl + / Ctrl - jumps.
constexpr qreal preferredLevels[] = { 1.0 / 100, 1.0 / 50,  1.0 / 20,  1.0 / 10.0, 1.0 / 5.0,
                                      1.0 / 3.0, 1.0 / 2.0, 1.0 / 1.5, 1.0,        1 / 0.75,
                                      2.0,       3.0,       4.0,       5.0,        6.0,
                                      7.0,       8.0,       9.0,       10.0,       11.0,
                                      12.0,      13.0,      14.0,      15.0,       16.0,
                                      17.0,      18.0,      19.0,      20.0 };

inline bool fuzzyEqual(qreal a, qreal b)
{
    return std::fabs(a - b) < epsilon;
}

// Smallest zoom for an image: 2%, and never so small that either side is under one pixel
// (eog's set_minimum_zoom_factor).
inline qreal minimumZoomFor(const QSize &imageSize)
{
    qreal minimum = minZoom;
    if (imageSize.width() > 0)
        minimum = qMax(minimum, 1.0 / imageSize.width());
    if (imageSize.height() > 0)
        minimum = qMax(minimum, 1.0 / imageSize.height());
    return minimum;
}

// The zoom to move to when `requested` is asked for at `current`. The result is clamped to
// the allowed range, and a step never moves the opposite way to the one asked for: if the
// current level is already outside the range (a very small fit), zooming out stays put
// rather than jumping in.
inline qreal clampedTarget(qreal current, qreal requested, const QSize &imageSize)
{
    const qreal target = qBound(minimumZoomFor(imageSize), requested, maxZoom);
    if (requested < current && target > current)
        return current;
    if (requested > current && target < current)
        return current;
    return target;
}

// Factor for one step in at `zoom`: the multiplier, raised where needed so the shown
// percentage changes by at least one point.
inline qreal stepFactor(qreal zoom, qreal multiplier = defaultStepMultiplier)
{
    if (zoom <= 0)
        return multiplier;
    return qMax(multiplier, (zoom + minimumVisibleStep) / zoom);
}

// Zoom after `steps` steps from `zoom` (negative zooms out; fractions allowed for smooth
// wheels and touchpads). Like eog, the step size is taken at the starting level.
inline qreal steppedZoom(qreal zoom, qreal steps, qreal multiplier = defaultStepMultiplier)
{
    return zoom * std::pow(stepFactor(zoom, multiplier), steps);
}

// Next preferred level above `zoom`, or `zoom` itself if there is none.
inline qreal nextPreferredLevel(qreal zoom)
{
    for (const qreal level : preferredLevels) {
        if (level - zoom > epsilon)
            return level;
    }
    return zoom;
}

// Next preferred level below `zoom`, or `zoom` itself if there is none.
inline qreal previousPreferredLevel(qreal zoom)
{
    qreal result = zoom;
    for (const qreal level : preferredLevels) {
        if (zoom - level > epsilon)
            result = level;
        else
            break;
    }
    return result;
}

// Zoom that fits an image in the view with the given margin fraction. A side of the image
// given as 0 is ignored (fit to the other side only). Without upscale the image is never
// shown larger than actual size. Like eog's fit, the result is kept within 2%..2000%.
inline qreal fitZoom(const QSizeF &imageSize, const QSizeF &viewSize, qreal margin, bool upscale)
{
    qreal zoom = -1;
    if (imageSize.width() > 0)
        zoom = viewSize.width() * margin / imageSize.width();
    if (imageSize.height() > 0) {
        const qreal heightZoom = viewSize.height() * margin / imageSize.height();
        zoom = zoom < 0 ? heightZoom : qMin(zoom, heightZoom);
    }
    if (zoom <= 0)
        return 1.0;
    if (!upscale)
        zoom = qMin(zoom, 1.0);
    return qBound(minZoom, zoom, maxZoom);
}

// Where the image's leading edge should sit along one axis of the visible area, given the
// image's length on screen at the new zoom, the visible length, and where the image edge
// would be if the anchor point stayed fixed. An image shorter than the view is centred;
// a longer one follows the anchor but never leaves a gap at either end.
inline qreal constrainedImageStart(qreal imageLength, qreal viewLength, qreal anchoredStart)
{
    if (imageLength <= viewLength)
        return (viewLength - imageLength) / 2.0;
    return qBound(viewLength - imageLength, anchoredStart, 0.0);
}

} // namespace QVZoom

#endif // ZOOMMATH_H
