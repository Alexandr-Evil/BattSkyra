# BattSkyra · Windows x64

[Русский](../README.md) · [Compatibility](SUPPORTED-DEVICES.md) · [Build](../CONTRIBUTING.md)

Battery levels and local weather next to the Windows clock. Hover for a six-hour Open-Meteo forecast and per-device charge bars. Native C++17 / Win32, no account required for the default weather provider.

![Example hover card with sample data](card-dark144.png)

[0.9.1 RC2 pre-release](https://github.com/Alexandr-Evil/BattSkyra/releases/tag/v0.9.1) · [Report an issue](https://github.com/Alexandr-Evil/BattSkyra/issues/new/choose)

**Release candidate:** the installer is unsigned. Exit the previous version before upgrading. When removing an older version, disable its lock-screen widget first.

## Quick start

1. Open **Releases → Assets**. Run the Setup executable or extract the Windows x64 ZIP and launch **BattSkyra.exe**. GitHub's source archives do not contain the executable.
2. Select your city under **Settings → City and services**. Weather uses Open-Meteo by default. Optional WeatherAPI.com and AccuWeather sources require personal keys. Select a city on first launch.
3. Adjust the tooltip transparency (0–70%), low-battery threshold and weather display under **Widgets**. Review **Lock screen**: the overlay is opt-in for new profiles; existing preferences are retained.

Both packages store settings in the Windows user profile. City searches go to Open-Meteo; weather requests send coordinates to the selected provider. Starting with 0.3.2 the app checks **Alexandr-Evil/BattSkyra** at startup and every 24 hours. Both automatic checks and pre-releases are enabled by default and can be disabled in About. Since 0.9.1 RC2, About → Check now opens release notes and offers a download with size and SHA-256 verification. The installer is unsigned and requires confirmation. Portable users save a ZIP for manual extraction. Hardware coverage varies by receiver and firmware. From 0.3.3, the full installer and ZIP bundle HeadsetControl 4.4.0. Select the basic installation or omit the HeadsetControl folder to use native drivers only. Settings → Headsets controls battery polling. The helper runs locally; only the pinned executable in the HeadsetControl subfolder is accepted.

Derived from [Wedgu](https://github.com/unioneon/Wedgu) and [Wireless Device Battery Monitor](https://github.com/krisgfx9/Wireless-Device-Battery-Monitor). [GPL-3.0-or-later](../LICENSE). [Credits](../UPSTREAM-README.md) · [Notices](../installer/THIRD_PARTY_NOTICES.txt). Weather data by [Open-Meteo](https://open-meteo.com/), location data by [GeoNames](https://www.geonames.org/), [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/).
