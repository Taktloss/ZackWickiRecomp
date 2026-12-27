#pragma once

// The pointer of Zack & Wiki is drawn 30 times a second. With frames in between it is redrawn in every picture,
// where the mouse is right then (aurora_set_late_pointer).

namespace Wiimote::LatePointer {

// Emulation thread: where the virtual remote points now. `mouse` means that the mouse alone decides it, so the
// newest position can be asked for later.
void Publish(float x, float y, bool visible, bool mouse);
void Install();

} // namespace Wiimote::LatePointer
