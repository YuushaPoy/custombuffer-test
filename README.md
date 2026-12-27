# Custom Buffers

An open-source native mod for Minecraft Bedrock on Android, made for [LeviLauncher](https://github.com/LiteLDev/LeviLaunchroid). It gives materials extra textures of the frame being drawn, and can render shadow maps.

## Features

- `s_ScreenBuffer`: copy of the colour buffer drawn so far (half resolution when the game is not multisampled)
- `s_SceneDepthBuffer`: copy of the depth buffer drawn so far (raw depth in `.r`, 0 to 1)
- `s_ShadowMap`, `s_ShadowAll`, `s_ShadowColor`: shadow maps, including coloured shadows from glass and water
- `s_PrevScreenBuffer`: last frame's `s_ScreenBuffer` copy (never triggers a copy itself; for passes that draw before the ScreenBuffer is taken, such as opaque and alpha-tested terrain)
- `s_PrevSceneDepthBuffer`: last frame's `s_SceneDepthBuffer` copy (same rules as `s_PrevScreenBuffer`; something must declare `s_SceneDepthBuffer` for it to be filled)
- `DataPass` (`vec4`) / `s_PrevDataBuffer`: redraw a program into a mod owned half resolution target and read it next frame (see Data pass)
- `PointLight0..3` (`vec4`), `PointShadowPass` (`vec4`), `s_PointShadow` (v1.6.0, experimental): positions of nearby light sources found by the mod and a shadow atlas for them (see Point lights)
- `PrevViewProj` (`mat4`): last frame's `u_viewProj`, set by the mod right before each draw of a program that declares it (for reprojecting the previous-frame buffers)
- `s_ExtraBuffer` (experimental, v1.3.0): a screen-sized RGBA8 render target next to the game's colour output (see "Extra render target")
- Every buffer is only copied or drawn when a shader actually uses it

## Requirements

- Android 9 or newer, 64-bit ARM (`arm64-v8a`)
- [LeviLauncher](https://github.com/LiteLDev/LeviLaunchroid)
- Minecraft Bedrock **26.52**

## Installation

1. Install LeviLauncher.
2. Import `CustomBuffers.levipack` in the launcher's mod manager and enable it.
3. Launch Minecraft through LeviLauncher.

## Screen and depth buffers

Declare the samplers in the pass that needs them. The copy holds everything drawn before that pass.

```glsl
SAMPLER2D_AUTOREG(s_ScreenBuffer);
SAMPLER2D_AUTOREG(s_SceneDepthBuffer);

vec2 uv = gl_FragCoord.xy / vec2(textureSize(s_ScreenBuffer, 0));
vec2 duv = gl_FragCoord.xy / vec2(textureSize(s_SceneDepthBuffer, 0));
vec3 screen = texture2D(s_ScreenBuffer, uv).rgb;
float depth = texture2D(s_SceneDepthBuffer, duv).r;
```

- Every program (pass) that declares the sampler gets its own copy, taken at its first draw of the frame: opaque, alpha-tested and transparent terrain can all use `s_ScreenBuffer` / `s_SceneDepthBuffer` in the same frame without overwriting each other (up to 8 programs per buffer; further programs share the last copy).
- A pass only sees what was drawn before it, so the opaque and alpha-test copies hold a partial scene; use the transparent pass (or `s_PrevScreenBuffer`) for effects that need the whole frame.
- Keep the depth sampler on **Point** filtering.
- Without the mod, the colour sampler is white and the depth sampler reads 1.0.
- When there is no copy for a draw (a world closing, a thumbnail render), the mod binds a 1x1 white texture. `textureSize(s_ScreenBuffer, 0).x < 8` tells a material to skip its effect.

## Previous frame (history)

```glsl
SAMPLER2D_AUTOREG(s_PrevScreenBuffer);
SAMPLER2D_AUTOREG(s_PrevSceneDepthBuffer);
uniform mat4 PrevViewProj;
```

- Late capture (v1.4.0): when no shader pass takes the screen / depth copy (a view without water or glass), the mod takes it itself, once per frame, before the first draw of a program that does not use our buffers (UI, ...) that follows the frame's last draw of a program that does (terrain, entities, hand). The number of those draws is learned from the two frames before. If the game clears the depth buffer in the middle of the frame (before it draws the hand), the capture is taken right before that clear instead (`glClear` is hooked for this; log lines `CLEAR ...` show the first 40 depth clears). It only runs when a program reads `s_PrevScreenBuffer` / `s_PrevSceneDepthBuffer` and the previous frame had no capture from a shader pass, and only on the default framebuffer. Log lines start with `LATE capture`.
- If nothing is captured for 4 frames in a row (no pass that takes the copy is drawing, for example in a world without water or glass in view), the previous-frame buffers fall back to the white 1x1 texture instead of serving an old picture.
- The previous-frame buffers are the last copies taken during the previous frame (normally the transparent pass, which sees the whole scene). They stay valid for every pass that draws **before** the pass that takes the new copy; a pass that draws after it reads the current frame's data instead.
- Both need a pass that declares `s_ScreenBuffer` / `s_SceneDepthBuffer`, otherwise nothing is ever copied and the 1x1 white fallback is bound.
- `PrevViewProj` equals the current matrix on the first frame. Positions are camera relative, so a reprojection also has to add the camera movement between the two frames to the position first.
- Reading the matrix needs the program to have `u_viewProj`, or both `u_proj` and `u_view` (then the camera matrix is `u_proj * u_view`; RenderChunk's opaque and alpha test programs are like this); programs with neither never get `PrevViewProj`. The log (`CustomBuffers.log`) has `PrevViewProj program=... prev loc=... u_viewProj loc=...` for every program that declares it, the mat4 uniforms it found when `u_viewProj` is missing, and the first three matrices that were set (`PrevViewProj set: ...`).

## Extra render target (experimental)

Opt-in. A program takes part only if it has two fragment outputs (the mod asks GL for the program's outputs) or declares a marker uniform `ExtraTarget`. Everything else is untouched.

- For a taking-part program the mod attaches its own RGBA8 texture, the size of the game's colour attachment 0, as `COLOR_ATTACHMENT1` of the game's current framebuffer. During the draw `glDrawBuffers` is `{ATT0, ATT1}` and blending of attachment 1 is off (`glDisablei`); afterwards both are put back.
- The shader writes the second output (`gl_FragData[1]`). The texture is cleared to 0 once per frame.
- Other programs read it with `SAMPLER2D_AUTOREG(s_ExtraBuffer)`. Before anything was drawn into it they get the 1x1 white fallback.
- Switched off for good (one log line) when the framebuffer is multisampled, would be incomplete, the game uses attachment 1 itself, or draw buffers / `glClearBufferfv` are missing. Without `glDisablei`, translucent draws blend into the extra target (warning in the log).
- Log lines start with `EXTRA`.
- Not verified on a device yet.

## Data pass (v1.5.0)

A program that declares `uniform vec4 DataPass;` is drawn a second time into a mod owned, half resolution RGBA8 target (own depth buffer, cleared once per frame). The second draw runs the same geometry with `DataPass.x = 1`, so the fragment shader can output its own data instead of a colour (an emissive mask, for example). `DataPass.x` is 0 again afterwards.

```glsl
uniform vec4 DataPass;
SAMPLER2D(s_PrevDataBuffer, 10);   // last finished frame's target; transparent black until the first one exists

if (DataPass.x > 0.5) { gl_FragColor = vec4(emissive, 0.0, 0.0, 1.0); return; }
```

- Only draws into the default framebuffer with a viewport of at least 64x64 are redrawn. Blending is off, the game's depth state is kept, the viewport (and scissor box) is halved.
- The target is double buffered: `s_PrevDataBuffer` always shows the previous completed frame. If nothing was redrawn for 4 frames (menus, another world) it reads black again.
- The geometry of such programs is drawn twice, so declare `DataPass` only on the programs that need it. If the target cannot be created the feature turns itself off (`DATA target ... could not be created` in the log); `DATA program=... DataPass loc=...` and `DATA frame=...` lines show what it found.

## Point lights (v1.6.0, experimental)

Opt-in: nothing happens unless a program declares `PointLight0`, `PointShadowPass` or `s_PointShadow`. The program must also declare `DataPass`, `CameraPosition`, `u_proj` and `u_view` (the mod needs them to unproject the scan).

**Scan.** Every 6 frames the `DataPass` program is redrawn into a quarter resolution target with `DataPass.x = 2`. The shader writes, for light sources, `rgb` = clip `w` packed as 24 bit over 0..256 blocks and `a = 1`; everything else `a = 0`. The pixels are read back asynchronously through a pixel pack buffer (result is processed 2 frames later), unprojected, clustered (3 blocks), and the nearest 4 become `PointLight0..3`. Lights stay for 150 frames after they were last seen.

**Uniforms.** `PointLight0..3` = `xyz` position relative to the camera, `w` = radius (14 blocks); unused lights are all zero.

**Shadows.** The program is redrawn per light (the nearest 2) and per cube face into a 3x2 tile atlas (`192` px tiles, one pair of rows per light, tile `(face % 3, light * 2 + face / 3)`), depth only, with `PointShadowPass = (face + 1, light, tileRes, radius)`. Face order 1..6 = +X, -X, +Y, -Y, +Z, -Z. The shader's vertex stage has to put the geometry into that face's frustum around `PointLight{light}`; `PointShadowPass.x = 0` outside the pass. `s_PointShadow` shows the last finished frame. Chunks that cannot reach a face (distance, pyramid) are skipped when `u_model` is a plain translation.

- Costs extra geometry replays; keep it on only for terrain. Log lines: `POINT ...`, `LIGHT frame=... found=...`.
- If a pixel pack buffer, depth texture or the atlas cannot be created the feature turns itself off.

## Shadows

The mod redraws the world from the sun into a depth map and gives it back to materials. The material decides what casts and what receives. A complete working pack is in [`example/shadow/`](example/shadow/), and [docs/shadows.md](docs/shadows.md) explains it step by step.

| Uniform / sampler | Declared by | Meaning |
| --- | --- | --- |
| `ShadowPass` (`vec4`) | opaque casters | `x = 1` while the mod redraws that program into the map |
| `ShadowTransparentPass` (`vec4`) | transparent casters (glass, water) | same, into the coloured all-casters map |
| `s_ShadowMap`, `s_ShadowAll`, `s_ShadowColor` | receivers | opaque depth, all-casters depth, colour of the nearest caster |
| `ShadowRes` (`vec4`) | casters | `x` = texels per side per cascade (256-4096, default 1024 if unset), `y` = depth bits (16 default, 24, 32 = float) |
| `ShadowCull` (`vec4`) | terrain casters | `x` = map radius in blocks (default 64), `y` = depth range (default 400), `z = 1` skips chunk draws outside the map |

- Every caster draw is issued into the shadow atlas; chunks outside the map volume are culled automatically.
- Receivers read the map finished in the **previous** frame, so use `LastCameraPosition` to line up with it.
- 2-Cascade Shadow Mapping (CSM) uses stabilized linear orthographic projection (Filament / MJP standard) with a 2-tile atlas:
  - Cascade 0 (near, 16 blocks radius): 32 texels/block at 1024 resolution for razor-sharp contact shadows.
  - Cascade 1 (far, 64 blocks radius): 8 texels/block covering the full 64-block view distance.
- Soft shadow edges use 4-tap PCF with smooth cascade blending and dynamic slope bias.
- The depth format fallback and polygon-offset bias are constants at the top of `src/GlHooks.cpp`.

## Build

Requires Android NDK r28c, Python 3, and xmake or CMake 3.22+.

```sh
# xmake
xmake f -y -p android -a arm64-v8a -m release --ndk=/path/to/android-ndk-r28c --ndk_sdkver=28
xmake -y

# CMake
cmake -S . -B build-cmake -DCMAKE_TOOLCHAIN_FILE=/path/to/android-ndk-r28c/build/cmake/android.toolchain.cmake -DANDROID_ABI=arm64-v8a -DANDROID_PLATFORM=android-28 -DANDROID_STL=c++_shared -DCMAKE_BUILD_TYPE=Release
cmake --build build-cmake --parallel
```

Both produce `CustomBuffers.so` and `CustomBuffers.levipack`.
