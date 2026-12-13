# Source provenance and distribution status — Starter v2.0.0

Modified development version, 2026-11-26. Private development baseline; this is not an authorization to redistribute. Preserve the root GPL text and original copyright notices. Do not assume that a GPL header changes the license of third-party material.

## Original foundation

Original ps5-native-app-boilerplate code: Copyright (C) 2026 BlackBearReloaded, GPL-3.0-or-later. Retain its existing notices and attribution, including in the generated runtime shim and default icon. The inherited `docs/ORIGINAL-NOTICES.md` describes the original foundation, including assets that are not in this starter. Only `sce_sys/icon0.png` is currently included as default presentation artwork. The runtime is reproduced by `tools/rebuild-libc.sh` and the source and manifests in `tooling/native/`; the original clean-room claim is an inherited attribution, not a new independent legal certification.

## Porting history

CannonBall-PS5 (JJBurtenshaw; production revision a8d1d838aeb786467bdc593c75dc8ad3314299ea) provided hardware-tested platform behavior. The original CannonBall engine is by Chris White and contributors and carries noncommercial conditions. The unused legacy `src/platform/ps5_cached_buffer.hpp` was removed from the active Starter source selection on 2026-11-26; its exact original bytes are retained in the private S09 audit and frozen v1 baseline. The active framebuffer preserves proven platform parameters; its complete authorship and permission chain still requires review. Keep the historical CannonBall license until that review is complete. No engine directory is included in the reviewed Starter source selection.

The controller and rumble infrastructure references OutRunners-PS5 v1.0.0 revision 02f10819b83ef59a0508462b76ac0955bad6b7b4. The code implements a generalized controller-slot manager and bounded rumble requests. The debug alphabet explicitly adapts glyphs from OutRunners-PS5. Preserve these notices. OutRunners upstream engine attribution: Sebastian Toyos and contributors, BSD-3-Clause, revision 4396d7119f0a30404b0bf4caf047c188c365a9f8; that engine is not included in the reviewed Starter selection. Do not infer additional licensing permission from similarity or shared bytes.

## Dependency and binary evidence

- SDL2 2.30.12, PS5 fork revision ee4c47dc0d617b3bc8f35108f9956baf228a1322, upstream Zlib license. The local modified patch and archive remain unchanged. The patch includes software-framebuffer/splash changes and EGL/Vulkan integration; pinning the original revision proves the base, not the origin of every addition. Obtain explicit provenance for the added code before redistribution.
- GNU libiconv 1.17, LGPL library: the retained intermediate ELF defines libiconv implementation symbols. The PacBrew archive is pinned. Collect the actual matching library source, recipe, notices and a reproducible relinking procedure before binary redistribution.
- LLVM libc++, libc++abi, libunwind and SDK libc appear as static link inputs. Actual extracted members and source/license mapping are still to be established; record linker extraction evidence during the independent clean build. SDK v0.42 and PacBrew v0.40.2 caches are private build inputs, not files in the generator source selection. The inherited notices are not proof of the absence of linked code.
- zlib 1.3.2 is a build-tool dependency. Its upstream notice must accompany any distribution of applicable code or binaries.

## Release gates

Before public distribution: resolve original authorship and licenses of retained port contributions and all SDL patch additions; map actual linked components to their licenses and corresponding sources; prepare complete notices and source/relinking materials; review the exact final distribution. Do not remove copyright notices or the historical CannonBall license solely on the basis of a filename or a code similarity check. The qualified private framework may continue to be used for development. No publication is authorized by this document.
