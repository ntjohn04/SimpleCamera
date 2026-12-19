# Simple Camera

A small SKSE plugin that makes Skyrim's ordinary third-person camera feel smooth and consistent. It does two things:

- **Camera lag.** The camera follows you softly when you move, and swings around you softly when you turn it, instead of being bolted to you. Each has its own setting, and both feel the same at any frame rate.
- **One camera position.** The camera no longer jumps when you draw or sheathe a weapon, or shifts sideways when you sprint. Small adjustments for melee, ranged and magic are possible.

It never touches the view direction, crosshairs or aiming, and first person is left alone. The only zoom it changes is the one built into some animations, such as sprinting, which it switches off by default. Your own field of view and bow zoom stay as they are.

## Requirements

- Skyrim Special Edition 1.7.104. This is the version the mod is developed against. The plugin is built to load on other SE and AE versions too, but those are untested. VR is not supported.
- [SKSE64](https://skse.silverlock.org/)
- [Address Library for SKSE Plugins](https://www.nexusmods.com/skyrimspecialedition/mods/32444)
- Optional: SKSE Menu Framework, to change the settings in game

## Settings

In the SKSE Menu Framework window, or in `SKSE/Plugins/SimpleCamera.ini`:

| Setting | Default | Meaning |
| --- | --- | --- |
| `bEnabled` | 1 | 0 gives you Skyrim's own camera back |
| `fCameraLag` | 0.25 | Movement lag: softness when you move, in seconds. 0 is rigid, 0.5 is very loose |
| `fMouseLag` | 0.15 | Mouse lag: softness when you turn the camera, in seconds. The view direction itself always responds at once |
| `fSideOffset` | 35 | Right is positive, 0 is centered. Vanilla is 30 |
| `fHeightOffset` | -10 | Higher number, higher camera. Vanilla is -10 |
| `fMeleeSide`, `fMeleeHeight` | 0, 0 | Added to the position while a melee weapon is drawn |
| `fRangedSide`, `fRangedHeight` | 10, 5 | The same for bows and crossbows |
| `fMagicSide`, `fMagicHeight` | 0, 0 | The same for spells and staves |
| `bNoLagAimingBow` | 1 | No lag while you aim a bow or crossbow, so that you stay clear of the crosshair |
| `bNoLagCasting` | 0 | The same while you cast a spell or use a staff |
| `bNoAnimationZoom` | 1 | Ignores the zoom (field of view change) built into some third-person animations, such as sprinting. 0 brings it back |

The weapon in the right hand decides which adjustment applies, or the left hand if the right is empty.

## Where it acts

| Situation | Camera |
| --- | --- |
| On foot, including combat, sneaking, swimming and beast forms | Lag and position |
| Aiming a bow or crossbow | Both lags pause (can be turned off) |
| Horse | Lag. Skyrim's own horse position is kept |
| Dialogue | Lag fades out on entry and returns afterwards |
| First person, kill cameras, bleedout, dragon riding, furniture camera, free camera | Untouched |

## Compatibility

- **SmoothCam, Cinemacam:** use one or the other. If either is loaded, Simple Camera switches itself off and says so in its log and menu page.
- **No Furniture Camera:** furniture it keeps in the normal camera gets the lag too.
- **Mods that add camera movement or noise:** Simple Camera only adds to the camera position and never replaces it, so effects stack.
- **Animation mods:** offsets that animations ease in through `StartAnimatedCameraDelta` (in Skyrim: sprinting, also in beast forms) are ignored. Animated cameras that cut in are left alone.
- **Mods that change `fOverShoulder...` in an INI:** Simple Camera's position wins while it is enabled.

## How it works

Skyrim rebuilds the third-person camera position from nothing every frame. Simple Camera hooks that one update function (for walking and for horses), lets the game finish, and adds a small trailing distance. Nothing accumulates in the game's own data. When the mod should not act, it stops feeding movement in and the trail fades out by itself.

The trail follows the player's eye point, including the height animations give it, so a sudden change of height in an animation becomes a glide as well.

The trail is checked against walls with the game's own collision sweep. The position uses Skyrim's existing over-the-shoulder settings, changed in memory only, so the game still handles zoom, walls and arrow aim for it.

The plugin stores nothing in your save and can be removed at any time.

## Building

You need Visual Studio 2022 or newer with the "Desktop development with C++" workload.

```powershell
git submodule update --init --recursive
./build.ps1
```

This builds the plugin, runs the tests and writes a zip for your mod manager to `dist`. The first build downloads and compiles the dependencies and takes a while.

## License

[GPL-3.0](LICENSE), as required by [CommonLibSSE-NG](https://github.com/alandtse/CommonLibVR/tree/ng). The bundled SKSE Menu Framework header is under its own [MIT license](extern/SKSEMenuFramework/LICENSE).
