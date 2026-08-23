// Copyright 2026 Dolphin Emulator Project
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

// The Android frontend has no equivalent of DolphinQt's HotkeyScheduler, so hotkeys were never
// polled and therefore never did anything. This is a minimal scheduler that runs for the duration
// of an emulation session and implements the "Emulation Speed" hotkey group.
namespace AndroidHotkeys
{
// Starts the polling thread. Safe to call when a thread is already running (it does nothing).
void Start();

// Stops the polling thread and joins it. Safe to call when no thread is running.
void Stop();
}  // namespace AndroidHotkeys
