# Releases

Five parts, each released on its own, with its own tag. A new theme needs no new firmware and no new phone app.

| Part | Command | Tag | Files |
|---|---|---|---|
| The watch's firmware | `tools/release.py firmware` | `v0.13` | four `.bin` files |
| The phone's app | `tools/release.py app` | `app-v0.2` | `OrbitWatch-0.2.apk` |
| Themes | `tools/release.py themes` | `themes-1` | `catalog.json`, an `.owp` for each theme, banners |
| Faces | `tools/release.py faces` | `faces-1` | `catalog.json`, an `.owp` for each face |
| The watch's apps | `tools/release.py watchapps` | `watchapps-1` | `catalog.json`, an `.owp` for each app |

Each has `SHA256SUMS` too. `tools/release.py status` shows the last release of each part and what changed since.

## Versions

- Firmware: `FIRMWARE` in `firmware/OrbitWatch/OrbitWatch.ino`. The phone's app: `versionName` and `versionCode` in `android/app/build.gradle.kts`.
  The tag is made of them; the script stops if they were not raised since the last release.
- Themes, faces, apps: each package has its own `version` in `manifest.json`, raised with every change; the script stops if a changed package has the
  old one. A theme with a `face` counts as changed when that face changes. The number in the tag only counts the releases.
- A release of packages always holds all of them, also those that did not change: the newest one is enough.

## Making one

1. Raise the version, commit.
2. `tools/release.py <part>` builds from a clean copy of the last commit into `build/release/<tag>/`. Files that are not in git do not get in.
   `--try` builds even when the version was not raised, only to check that it builds.
3. Complete the notes, `build/release/<tag>.md`.
4. Run the printed commands: the tag, the push, `gh release create`. The script itself never publishes.

Only the firmware is marked as GitHub's "Latest".

## catalog.json

What the phone's app will read to offer downloads. The app does not do it yet.

```json
{
 "catalog": 1,
 "type": "theme",
 "release": "themes-1",
 "packages": [
  {
   "id": "theme-orbit",
   "name": "Orbit",
   "version": 11,
   "engine": 5,
   "file": "theme-orbit-11.owp",
   "size": 123456,
   "sha256": "...",
   "banner": "theme-orbit-11.jpg"
  }
 ]
}
```

- `catalog`: the format, 1. `type`: `theme`, `face` or `app`. `engine`: the least the watch must have. `banner` only if the package has one.
- The newest release of a part: in `https://api.github.com/repos/Endruch/OrbitWatch/releases`, the highest number among the tags `themes-<n>`,
  `faces-<n>` or `watchapps-<n>`.
- Its files: `https://github.com/Endruch/OrbitWatch/releases/download/<tag>/<file>`.
- An update is there when the `version` in the catalog is higher than the installed one. After a download the size and `sha256` are checked before installing.
