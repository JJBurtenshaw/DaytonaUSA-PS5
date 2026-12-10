# DaytonaUSA-PS5

**Native PlayStation 5 recompilation of the classic Daytona USA arcade racing experience.**

## Project status

**December 10, 2026 — native PS5 installer development planned**

Native application development and private standalone installer engineering are complete within their qualified scope. The production application has been extensively tested on actual PlayStation 5 hardware, including its final title metadata, application icon and background artwork.

The independent physical-PC installation, final startup ROM error handling, strict reference reproduction, live installer recovery, final metadata registration and release documentation are complete within their recorded qualification scope. The public v1.0.0 release has been postponed while we investigate a self-contained installer that generates and builds the game directly on the PS5 using user-supplied ROMs. The PC-based reference build remains qualified; the on-console installer has not yet been implemented or qualified. Final publication review remains applicable.

**Public downloads are not yet available.**

## Features

- Native PlayStation 5 execution
- Hardware-accelerated Vulkan rendering
- Original arcade pacing at approximately 57.524 FPS
- Beginner, Advanced and Expert courses
- Native stereo audio, including FM and PCM sound
- DualSense analogue steering, acceleration and braking
- In-game pause and settings menu
- Adjustable steering sensitivity
- Persistent application settings and arcade EEPROM data
- Free Play support
- Missing or invalid ROM archive errors with the complete installation path
- Original 4:3 and enhanced widescreen display modes

## Enhanced display options

Three independent display settings allow players to choose between the original arcade presentation and enhanced widescreen configurations.

| Setting | Default |
| --- | --- |
| Widescreen (3D) | On |
| Wide background (2D) | On |
| Stretch to fill screen | Off |

The original 4:3 arcade presentation remains available.

## Development achievements

### Native execution and rendering

The project has progressed from initial native execution experiments to a fully interactive application running directly on PlayStation 5 hardware.

A native Vulkan renderer has been integrated and qualified. The production application preserves original arcade pacing rather than accelerating gameplay to an arbitrary modern refresh rate.

### Performance and memory optimization

Extensive profiling and optimization have addressed geometry processing stalls, memory allocation overhead, texture processing, raster ordering and audio buffer management.

Notable development milestones include:

- Reduction of an observed geometry processing stall from approximately 307.6 ms to 0.342 ms.
- Elimination of identified unbounded audio buffer growth.
- Reductions in peak memory consumption.
- Reusable rasterization and callback storage.
- Texture descriptor and shading lookup caches.

Optimizations were evaluated against established correctness and performance baselines.

### Reproducible builds

The production executable has been reproduced byte-for-byte from authenticated source and dependency inputs, including the local generation of game-derived code from user-supplied ROMs.

| Reproducibility milestone | Result |
| --- | ---: |
| Freshly compiled host generator objects | 362/362 exact |
| Freshly compiled native application objects | 399/399 exact |
| Native build recipe outputs | 403/403 exact |
| Complete ROM-to-executable reproduction | Passed |

### Standalone installer

A private, self-contained source-based installation system has been developed and qualified.

Testing has included fresh online installation, cached repeat installation and installation within a newly provisioned Ubuntu 24.04 WSL2 distribution. Existing identical installations are preserved, while modified or unexpected installation contents are rejected.

The reference installer was independently reproduced on a second physical PC. The final startup revision was subsequently hardware-tested and reproduced by the strict reference installer on the development host. The portable host provisioning and resume path was qualified live. These are separate component qualifications, not a claim that the final metadata package was rebuilt end-to-end on the second PC.

### Hardware qualification

| Qualification | Result |
| --- | --- |
| Accepted production hardware frames | 175,529 |
| Qualified production hardware sessions | 8 |
| Beginner course | Passed |
| Advanced course | Passed |
| Expert course | Passed |
| Native audio | Passed |
| Settings and EEPROM persistence | Passed |
| Final presentation operator checks | 15/15 passed |

Testing combines measured runtime evidence, reproducible build verification and direct operator observations on actual PS5 hardware. The final presentation checks cover the title name, icon, selection and launch backgrounds, gameplay, controls, audio, display options, shutdown and settings persistence.

## Release roadmap

- [x] Native application development
- [x] Native audio and controller integration
- [x] Performance and memory optimization
- [x] Vulkan rendering
- [x] Production application polish
- [x] Reproducible native and host builds
- [x] Private release and dependency audit
- [x] Standalone build and installation utility
- [x] Final title metadata and artwork
- [x] PS5 presentation testing
- [x] Consolidated presentation checkpoint freeze
- [x] Independent physical-PC installation
- [x] Startup ROM error handling and strict reproduction
- [x] Live portable provisioning and resume
- [x] Final metadata registration and persistence
- [x] Final release documentation
- [ ] Native PS5 installer feasibility and implementation
- [ ] On-console build and installation qualification
- [ ] Final publication licensing and rights clearance
- [ ] v1.0.0 public release

## Distribution

The preferred release model is now a native PS5 installer that locally generates the required game-derived code using ROM files supplied by the user, without requiring users to install a PC compiler toolchain. The design is subject to feasibility testing and qualification.

This repository currently serves as a development progress page. It does not provide the application executable, game-derived code, ROMs, private build materials or installer.

The source-based distribution remains private pending final publication clearance, including applicable source-license obligations, interactive legal notices and third-party presentation rights. No ROM archives, ROM-derived generated game code or compiled game executable are planned for distribution. Users must supply their own lawfully obtained compatible ROM dumps.

## Acknowledgements

Daytona USA is the original work of SEGA and its arcade development teams.

This independent project is made possible by the work of the broader emulation, recompilation, graphics programming and PlayStation homebrew communities.

Full upstream acknowledgements, dependency credits and applicable licensing notices will accompany any authorized release.

---

*An independent homebrew project. Not an official SEGA or Sony Interactive Entertainment product.*
