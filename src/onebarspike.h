#ifndef ONEBARSPIKE_H
#define ONEBARSPIKE_H

// THROWAWAY SPIKE: the slim bar as the whole title bar (frameless window), switched on with
// QEOG_ONE_BAR=1 on Linux only. To be reverted; not designed, not tested.

class QMainWindow;
class QVZoomBar;

namespace OneBarSpike {
bool enabled();
void install(QMainWindow *window, QVZoomBar *bar);
} // namespace OneBarSpike

#endif // ONEBARSPIKE_H
