# Changelog

## [v0.4.1]

### Fixed

	- Fix crash on exit after entering Settings right column.

# Changelog

## [v0.4]

### Added

	- Playback settings (expanded):
	  - Status Overlay (battery/clock bar visibility)
	  - Control Bar Width (Compact / Normal / Wide)
	  - Video Rotation (rotate video for vertical content)
	- Audio settings (new options):
	  - Max volume (100–200% boost)
	  - Audio channels (Stereo / Mono downmix)
	  - Volume normalization (loudnorm On/Off)
	  - Audio delay (-300 ms to +300 ms)
	  - Audio track at startup mode
	  - Preferred audio language selection
	- Subtitle settings (new options):
	  - Subtitle size (50% to 200%, 10% steps)
	  - Subtitle delay (-300 ms to +300 ms)
	  - Subtitle position (0% bottom to 100% top)
	- Interface settings:
	  - Bold toggle for fonts (default: ON)
	  - Live config refresh/sync for theme, font, font size, and panel opacity across screens/instances
	- New Settings UI helpers for content clipping and scroll handling (SettingsContentClip, SettingsRowScroll, SettingsTouchScroll)
	
### Changed

	- Font selector redesigned: fonts are now grouped by family (single entry per font, no separate Regular/Bold entries in the list), with a Bold checkbox.
	- Transparent Panels setting simplified from 3 states (Solid/Semi/Transparent) to a 2-state toggle (ON/OFF). Legacy semi configs are treated as ON.
	- Main Menu UI: cleaner option labels, adjusted font sizes, selection arrow shown on menu options (not on Exit), and updated footer hint format.
	- Settings UI/layout: more compact left sidebar, wider content panel, improved row spacing (scaled by font size), and better readability/alignment.
	- File Browser UI/layout: more compact source sidebar, wider content area, improved header/column alignment, and refined saved-server card visuals/layout.
	- About screen: larger panel/tabs, improved content layout, and version text placed inside the panel.
	- Save confirmation feedback: “Saved to SD card” notice duration increased to 1500 ms.
	- Font pack refreshed (new Regular/Bold font families).

### Performance

	- Reduced per-frame config file reads by using active in-memory settings in UI loops (Main Menu / About / File Browser).
	- Config reload made lightweight (throttled checks; reload only on change, with periodic fallback).
	- Reduced backdrop gradient draw cost.	

### Fixed

	- Fixed a crash when disconnecting a USB drive during playback.

