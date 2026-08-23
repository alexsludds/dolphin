// Copyright 2026 Dolphin Emulator Project
// SPDX-License-Identifier: GPL-2.0-or-later

#include "jni/HotkeyPoller.h"

#include <chrono>
#include <cmath>
#include <thread>

#include <fmt/format.h>

#include "AudioCommon/AudioCommon.h"

#include "Common/Config/Config.h"
#include "Common/Flag.h"
#include "Common/Thread.h"

#include "Core/AchievementManager.h"
#include "Core/Config/MainSettings.h"
#include "Core/Config/UISettings.h"
#include "Core/Core.h"
#include "Core/HotkeyManager.h"
#include "Core/System.h"

#include "InputCommon/ControlReference/ControlReference.h"
#include "InputCommon/ControllerInterface/ControllerInterface.h"

#include "VideoCommon/OnScreenDisplay.h"

namespace AndroidHotkeys
{
namespace
{
// Matches the polling interval DolphinQt's HotkeyScheduler uses, which is well below one frame.
constexpr auto POLL_INTERVAL = std::chrono::milliseconds(5);

Common::Flag s_stop_requested;
std::thread s_thread;

void ShowEmulationSpeed()
{
  const float emulation_speed = Config::Get(Config::MAIN_EMULATION_SPEED);

  // Hardcore mode forces the speed limit back up to 100% and says so itself, so don't first
  // announce a speed that's about to be overridden. Matches HotkeyScheduler.
  if (AchievementManager::GetInstance().IsHardcoreModeActive() && emulation_speed < 1.0f &&
      emulation_speed > 0.0f)
  {
    return;
  }

  OSD::AddMessage(emulation_speed <= 0 ?
                      "Speed Limit: Unlimited" :
                      fmt::format("Speed Limit: {}%", std::lround(emulation_speed * 100.f)));
}

// Mirrors HotkeyScheduler's handling so that fast-forwarding can optionally mute audio, which
// otherwise plays back at whatever rate the emulation is running at.
void ApplyFastForward(Core::System& system, bool fast_forward)
{
  Core::SetIsThrottlerTempDisabled(fast_forward);

  if (fast_forward && !Config::Get(Config::MAIN_AUDIO_MUTED) &&
      Config::Get(Config::MAIN_AUDIO_MUTE_ON_DISABLED_SPEED_LIMIT))
  {
    Config::SetCurrent(Config::MAIN_AUDIO_MUTED, true);
    AudioCommon::UpdateSoundStream(system);
  }
  else if (!fast_forward && Config::Get(Config::MAIN_AUDIO_MUTED) &&
           Config::GetActiveLayerForConfig(Config::MAIN_AUDIO_MUTED) ==
               Config::LayerType::CurrentRun)
  {
    Config::DeleteKey(Config::LayerType::CurrentRun, Config::MAIN_AUDIO_MUTED);
    AudioCommon::UpdateSoundStream(system);
  }
}

void Run()
{
  Common::SetCurrentThreadName("AndroidHotkeys");

  Core::System& system = Core::System::GetInstance();
  bool was_fast_forwarding = false;

  while (!s_stop_requested.IsSet())
  {
    std::this_thread::sleep_for(POLL_INTERVAL);

    // Reading the mapped inputs here is also what makes EmulationActivity swallow the key events
    // for mapped hotkey buttons: the Android input backend reports an event as consumed when the
    // input behind it has been polled recently.
    g_controller_interface.SetCurrentInputChannel(ciface::InputChannel::Host);
    g_controller_interface.UpdateInput();

    if (!HotkeyManagerEmu::IsEnabled())
      continue;

    if (Core::GetState(system) == Core::State::Stopping || Core::IsUninitialized(system))
      continue;

    Core::UpdateInputGate(Config::Get(Config::MAIN_FOCUSED_HOTKEYS));
    HotkeyManagerEmu::GetStatus(false);

    const bool fast_forward = HotkeyManagerEmu::UpdateFastForward();
    if (fast_forward != was_fast_forwarding)
    {
      ApplyFastForward(system, fast_forward);
      OSD::AddMessage(fast_forward ? "Fast forward: on" : "Fast forward: off");
      was_fast_forwarding = fast_forward;
    }

    if (HotkeyManagerEmu::IsPressed(HK_DECREASE_EMULATION_SPEED, false))
    {
      auto speed = Config::Get(Config::MAIN_EMULATION_SPEED) - 0.1;
      if (speed > 0)
      {
        speed = (speed >= 0.95 && speed <= 1.05) ? 1.0 : speed;
        Config::SetCurrent(Config::MAIN_EMULATION_SPEED, speed);
      }
      ShowEmulationSpeed();
    }

    if (HotkeyManagerEmu::IsPressed(HK_INCREASE_EMULATION_SPEED, false))
    {
      auto speed = Config::Get(Config::MAIN_EMULATION_SPEED) + 0.1;
      speed = (speed >= 0.95 && speed <= 1.05) ? 1.0 : speed;
      Config::SetCurrent(Config::MAIN_EMULATION_SPEED, speed);
      ShowEmulationSpeed();
    }
  }

  // Don't leave the throttler disabled (or the audio muted) for the next session.
  if (was_fast_forwarding)
    ApplyFastForward(system, false);
}
}  // namespace

void Start()
{
  if (s_thread.joinable())
    return;

  HotkeyManagerEmu::ClearFastForward();
  HotkeyManagerEmu::Enable(true);

  s_stop_requested.Clear();
  s_thread = std::thread(&Run);
}

void Stop()
{
  s_stop_requested.Set();

  if (s_thread.joinable())
    s_thread.join();

  HotkeyManagerEmu::ClearFastForward();
}
}  // namespace AndroidHotkeys
