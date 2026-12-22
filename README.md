# NBT Store plugins

This repository publishes the [plugin releases](https://github.com/spector15155/nbt-store-plugins/releases) that appear in NBT Store for Android. Each [plugin manifest](plugins/) selects files from a specific upstream release and pins the download by SHA-256. The packer uses the original binaries without recompiling them.

## Available packages

| Plugin | Store package | Upstream release |
| --- | --- | --- |
| [Android Auto](plugins/aa/plugin.json) | `aa.zip` contains `nbt-aad`, `kombi-player` and the iDrive PluginApp | [NBT-AAD · v1.9.133](https://github.com/Sq00ky/Supra-iDrive6-Android-Auto/releases/tag/v1.9.133) |
| [Android Auto tile](plugins/aa-tile/plugin.json) | `aa-tile.zip` contains the standalone tile program | [nbt-aa-tile · v5](https://github.com/deathwalker80/nbt-aa-tile/releases/tag/v5) |

New Android Auto packages include both programs from the same upstream release. For the original six-file 1.9.133 archive, the Android client downloads and verifies the matching cluster player separately.

**The tile is a separate download.** The Store installs the tile executable without boot scripts. Starting it automatically requires separate integration.

## Check the catalog

Run the [packer](tools/pack.py) from the repository root with Python 3 and internet access. It uses the Python standard library.

```sh
python tools/pack.py check
```

This downloads the pinned assets, validates their contents and builds each package in memory. A successful run prints the plugin ID, version and package size for each manifest. If a checksum changes, verify the upstream release before updating the manifest.

## Build one release locally

```sh
python tools/pack.py release aa/v1.9.133 dist
```

The tag must match the ID and version in [the Android Auto manifest](plugins/aa/plugin.json). This example writes `aa.zip`, `NOTES.md`, `title.txt` and `asset-name.txt` under `dist/`. It does not publish anything.

Every ZIP includes `package.npm` with the size and SHA-256 of each payload file. The `firmware deferred` entry leaves the compatibility decision to the head unit. The Android Auto archive excludes `pf_aa`. The tile archive excludes boot scripts, `hook.txt` and `aa-menu-look`.

## Add or update a plugin

1. Create or edit `plugins/<id>/plugin.json`. Use the same lowercase ID for the directory and manifest.
2. Select a release that permits redistribution. Record its repository, tag, asset hashes, license and required notice.
3. Map each archive member to its destination filename. Use `dest` for a single file or `members` for files inside a ZIP.
4. Run the catalog check and submit the manifest in a pull request. Leave downloaded assets and generated ZIPs out of Git.

<details>
<summary>Example PluginApp manifest and validation rules</summary>

```json
{
  "id": "my-plugin",
  "name": "My plugin",
  "version": "1.0.0",
  "kind": "pluginapp",
  "packageId": "NpmMyPlugin",
  "license": "PolyForm-Noncommercial-1.0.0",
  "notice": "Required Notice: state the copyright the upstream license requires",
  "summary": "One line that will appear in the release notes.",
  "upstream": {"repository": "owner/name", "tag": "v1.0.0"},
  "assets": [
    {
      "name": "NpmMyPlugin.zip",
      "sha256": "64 lowercase hex characters",
      "members": {
        "NpmMyPlugin/libNpmMyPlugin.so": "libNpmMyPlugin.so",
        "NpmMyPlugin/NpmMyPlugin.manifest": "NpmMyPlugin.manifest",
        "NpmMyPlugin/NpmMyPlugin.xml": "NpmMyPlugin.xml",
        "NpmMyPlugin/NpmMyPlugin_ALL_Texts.zip": "NpmMyPlugin_ALL_Texts.zip",
        "NpmMyPlugin/NpmMyPlugin_ALL_Images.zip": "NpmMyPlugin_ALL_Images.zip"
      }
    }
  ]
}
```

Rules CI enforces:

- The directory name, the `id`, and the release tag agree. The tag pushed after merge is `my-plugin/v1.0.0`.
- `version` is `major.minor.patch`, each component from 0 to 999, and it matches that tag.
- `kind` is `pluginapp` for an `Npm*` add-on. `packageId` matches `Npm` plus letters and digits, and it is not `NpmManager`. `android-auto` is reserved for `aa`.
- `upstream.repository` is `owner/name` on GitHub. `tag` is the existing release tag. CI downloads `https://github.com/owner/name/releases/download/<tag>/<asset>`.
- Every asset has the SHA-256 of the exact bytes CI must download. If the upstream tag moves, the pull request must update the hash and the reviewers can see that.
- List every file that goes into the package and no others. A whole-file asset uses `"dest": "filename"` instead of `members`.
- A `pluginapp` package is exactly `lib<PackageId>.so`, `<PackageId>.manifest`, `<PackageId>.xml`, `<PackageId>_ALL_Texts.zip`, and `<PackageId>_ALL_Images.zip`.
- Libraries and `nbt-aad` must be ARM ELF32 little-endian. The manifest and XML must be the PluginApp files the head unit already expects. Resource zips must be intact.
- The license must allow this repository to redistribute the bytes. Put that license name in `license` and the notice its text requires in `notice`.

CI rejects install scripts, `hook.txt`, `hmiplugins`, symlinks, extra files, a missing hash, and a package that mixes two plugins. Do not ask CI to clone a source tree or run a compiler. Packaging is the only step.

</details>

## Publish a release

After the pull request merges, a maintainer pushes a tag of the form `<id>/v<major>.<minor>.<patch>` on the reviewed commit. CI publishes one GitHub release with one ZIP named `<id>.zip`. For example, upstream tile build `v5` corresponds to catalog tag `aa-tile/v5.0.0`.

## License

Each package keeps the license of its upstream project. Android Auto and the tile are PolyForm Noncommercial 1.0.0. Noncommercial use only.

Required Notice: Copyright (c) 2026 nanaisu - NBT-AAD (https://github.com/Sq00ky/Supra-iDrive6-Android-Auto)

This catalog is not affiliated with or endorsed by the NBT-AAD author, BMW, MINI, or Google.
