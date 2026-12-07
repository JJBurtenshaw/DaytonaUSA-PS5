# DaytonaUSA-PS5

**Native PlayStation 5 recompilation of the classic Daytona USA arcade racing experience.**

## Project status

**December 7, 2026 — v1.0.0 release preparation**

Native application development and private standalone installer engineering are complete within their qualified scope. The production application has been extensively tested on actual PlayStation 5 hardware, including its final title metadata, application icon and background artwork.

Final presentation testing has passed. The consolidated presentation checkpoint freeze, documentation, licensing compliance and distribution qualification remain outstanding.

**Public downloads are not yet available.**

## Features

- Native PlayStation 5 execution
- Hardware-accelerated Vulkan rendering
- Independent software-renderer fallback
- Original arcade pacing at approximately 57.524 FPS
- Beginner, Advanced and Expert courses
- Native stereo audio, including FM and PCM sound
- DualSense analogue steering, acceleration and braking
- Sequential gear shifting and four selectable camera views
- Controller disconnection and reconnection support
- In-game pause and settings menu
- Adjustable steering sensitivity
- Persistent application settings and arcade EEPROM data
- Free Play support
- Original 4:3 and enhanced widescreen display modes
- Native PS5 home screen presentation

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

A native Vulkan renderer has been integrated and qualified while retaining the independent software-rendering implementation. The production application preserves original arcade pacing rather than accelerating gameplay to an arbitrary modern refresh rate.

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

The independent WSL installation was performed on the development host; independent physical-machine and final distribution qualification remain outstanding.

### Hardware qualification

| Qualification | Result |
| --- | --- |
| Accepted production hardware frames | 175,529 |
| Qualified production hardware sessions | 8 |
| Beginner course | Passed |
| Advanced course | Passed |
| Expert course | Passed |
| Native audio | Passed |
| Controller reconnection | Passed |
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
- [ ] Consolidated presentation checkpoint freeze
- [ ] Documentation and licensing compliance
- [ ] Final distribution hardware qualification
- [ ] v1.0.0 public release

## Distribution

The intended release uses a source-based installer that locally generates the required game-derived code using ROM files supplied by the user.

This repository currently serves as a development progress page. It does not provide the application executable, game-derived code, ROMs, private build materials or installer.

Public distribution remains blocked pending completion of licensing, permissions, dependency redistribution and corresponding-source compliance requirements, including review of the presentation artwork.

## Acknowledgements

Daytona USA is the original work of SEGA and its arcade development teams.

This independent project is made possible by the work of the broader emulation, recompilation, graphics programming and PlayStation homebrew communities.

Full upstream acknowledgements, dependency credits and applicable licensing notices will accompany any authorized release.

---

*An independent homebrew project. Not an official SEGA or Sony Interactive Entertainment product.*
