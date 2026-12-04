#include "qvwindowplatform.h"

namespace QVWindowPlatform {

bool showWindowMenu(QWindow *window, const QPoint &windowPos, const QPoint &globalPos)
{
    Q_UNUSED(window)
    Q_UNUSED(windowPos)
    Q_UNUSED(globalPos)
    return false;
}

bool setShadow(QWidget *window, bool on)
{
    Q_UNUSED(window)
    Q_UNUSED(on)
    return false;
}

} // namespace QVWindowPlatform
