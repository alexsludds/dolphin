# Fast-forward hotkeys on Android

This branch (`android-fastforward-hotkey`) adds mappable fast-forward hotkeys to Dolphin's
Android frontend, in both a **hold** and a **toggle** flavour.

Upstream Dolphin already creates and loads the `Hotkeys` input config on Android, but nothing
ever polled it — `HotkeyScheduler` lives in DolphinQt — so every hotkey was dead on Android and
there was no UI to map one.

## What changed

| File | Change |
| --- | --- |
| `Source/Core/Core/HotkeyManager.{h,cpp}` | New `HK_FAST_FORWARD_TOGGLE` hotkey in the Emulation Speed group, plus `HotkeyManagerEmu::UpdateFastForward()`, which combines the held hotkey with the toggle's latch so every frontend derives the state the same way. No default binding, so existing configs are untouched. |
| `Source/Core/DolphinQt/HotkeyScheduler.cpp` | Desktop uses `UpdateFastForward()`, so the new toggle works there too. |
| `Source/Android/jni/HotkeyPoller.{h,cpp}` | New. A small scheduler that runs for the duration of an emulation session and implements the Emulation Speed hotkey group. |
| `Source/Android/jni/MainAndroid.cpp` | Starts/stops the poller around the emulation host loop. |
| `Source/Android/jni/Input/EmulatedController.cpp` + `EmulatedController.kt` | `getHotkeys()` and `getHotkeySpeedGroup()` bindings. |
| `Source/Android/.../MenuTag.kt`, `SettingsFragmentPresenter.kt`, `strings.xml` | A **Hotkeys** screen in the settings, built from the existing controller mapping UI. |
| `Source/Android/app/build.gradle.kts` | `-PdolphinAbi=...` narrows the native ABI list. |
| `.github/workflows/android-apk.yml` | Builds an installable debug APK. |

Only the **Emulation Speed** group is listed in the Android settings screen, because that is the
only group the Android poller acts on. Listing the rest would let you map hotkeys that silently do
nothing.

## The two hotkeys

Both live under **Settings → Hotkeys → Emulation Speed**:

- **Disable Emulation Speed Limit** — fast-forwards for exactly as long as the button is held.
  (This is upstream's existing hotkey, `Tab` on desktop.)
- **Fast Forward (Toggle)** — one press turns fast-forward on, the next turns it off.

They can both be mapped at once, to different buttons. Fast-forward is active if *either* is
active. The toggle's latch is cleared when a game starts or stops.

Fast-forward means "remove the speed limit", the same as on desktop: the game runs as fast as the
device manages, rather than at a fixed multiplier.

The same screen also exposes **Increase/Decrease Emulation Speed**, which step the speed limit in
10% increments and are handled by the same poller.

## Building

```
cd Source/Android
./gradlew assembleDebug -PdolphinAbi=arm64-v8a
```

Or push the branch and let `.github/workflows/android-apk.yml` do it; the APK lands as a workflow
artifact. The debug build type uses the application ID `org.dolphinemu.dolphinemu.debug`, so it
installs alongside an official Dolphin build rather than replacing it.
