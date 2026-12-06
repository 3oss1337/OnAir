# Virtual microphone output

Goal: other Windows apps (Discord, Zoom, browser, OBS) can use OnAir's processed voice as their microphone.

## What is implemented in OnAir

- Output routing is unchanged: OnAir renders its processed signal to the **selected output device**.
- The UI has an **"Output to virtual mic"** toggle. When enabled, it:
  - shows whether the selected output device is a recognized virtual cable,
  - tells you which recording device other apps should select as their microphone,
  - warns when the selected output is a normal speaker/headphone output (which other apps cannot use as a mic).
- Recognition covers common cable families by name (VB-CABLE / A / B, VoiceMeeter / Aux / VAIO3, Scream). Detection is **advisory only** - you still select the device explicitly; nothing is auto-selected.

## What is NOT implemented

- OnAir does **not** create a Windows audio device by itself. There is **no in-house virtual audio driver** in this repository.
- A Windows virtual microphone requires a kernel audio driver (WDM/PortCls or similar), the Windows Driver Kit, administrator installation, and driver signing (test signing at minimum). That cannot be built or verified in this environment, and an unsigned driver is a real system-stability risk.
- The "driver + adapter" request is therefore split: the app-side adapter exists; the driver is documented but not delivered.

## How to use a virtual mic today (user-installed cable)

1. Install a virtual audio cable driver yourself (e.g. VB-CABLE, VoiceMeeter, Scream). It is not bundled with OnAir.
2. Start OnAir, select your **microphone** as input.
3. Select the cable's **playback** side as output (e.g. `CABLE Input (VB-Audio Virtual Cable)`).
4. Enable **"Output to virtual mic"**, turn on **Monitor output**, and switch **Master mute** off.
5. In the other app, select the cable's **recording** side as microphone (e.g. `CABLE Output (VB-Audio Virtual Cable)`).
6. If you also want to hear yourself, use Windows "Listen to this device" on the cable's recording device, or route the cable through a mixer.

Use headphones. Feedback is a routing/level problem, not something the app can prevent.

## If an in-house driver is wanted later

Prerequisites on a real Windows machine with admin rights:

- Visual Studio + Windows Driver Kit (WDK).
- A PortCls/WDM audio driver project exposing a virtual capture endpoint.
- Test signing enabled (`bcdedit /set testsigning on`) or a signed driver.
- Installation/verification procedure and a rollback plan.

This is a separate, approved phase with its own risks; nothing of it is implemented.
