#pragma once

#include <aurora/aurora.h>
#include <aurora/event.h>

namespace settings_overlay {
// Apply persistent controller settings once Aurora has discovered host devices.
void InitializeRuntimeSettings() noexcept;
// Draw the F10 settings bar before each Aurora present.
void HandleEvents(const AuroraEvent* events) noexcept;
void Draw() noexcept;
bool StartupScreenVisible() noexcept;
// The setup menu before the game starts, unless it is switched off. It always stays in a window, the saved
// display mode follows with PLAY.
void OpenStartMenu(bool allowed) noexcept;
bool StartMenuOpen() noexcept;
bool BootShadersReady() noexcept; // nothing left to compile, or it took too long
void NotifyStrapInputAccepted() noexcept;
void AdvancePresentedFrame() noexcept;
// Put host controllers back to a neutral state before the process ends.
void ReleaseControllers() noexcept;
} // namespace settings_overlay
