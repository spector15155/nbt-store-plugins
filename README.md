# NBT Store plugins

This repository publishes the [plugin releases](https://github.com/spector15155/nbt-store-plugins/releases) that appear in NBT Store for Android. Vehicle Monitor builds from source. For upstream packages, each [plugin manifest](plugins/) pins the download by SHA-256.

## Available packages

[Vehicle Monitor](vehicle-monitor/) displays engine data, temperatures, estimated longitudinal acceleration and vehicle readings on the head unit.

[Android Auto tile](plugins/aa-tile/plugin.json) installs the tile executable without boot scripts. Android Auto itself is distributed by [Sq00ky](https://github.com/Sq00ky/Supra-iDrive6-Android-Auto/releases) and is a separate built-in source on Android.

## Build and publish

```sh
python -m unittest discover -s tests
python tools/pack.py check
python tools/pack.py release aa-tile/v5.0.0 dist
```

Create a directory under `plugins/` for each plugin. Its name must match the ID in `plugin.json`. Pin every upstream asset by SHA-256 and explicitly select each file to install. Run the checks before pushing a tag of the form `<id>/v<version>`. The release workflow publishes a reproducible `<package-id>-<version>.nbtpkg` and an `index.json` for that release.

The first member of each package is `manifest.json`. It lists the content hashes, destinations and file modes. The phone transfers the original package to the head unit. Add this repository in **Tools → Repositories** to see all versions, or add an individual release's index URL for a fixed snapshot.

## License

Each package keeps the license of its upstream project. Android Auto and the tile are PolyForm Noncommercial 1.0.0. Noncommercial use only.

Required Notice: Copyright (c) 2026 nanaisu - NBT-AAD (https://github.com/Sq00ky/Supra-iDrive6-Android-Auto)

This catalog is not affiliated with or endorsed by the NBT-AAD author, BMW, MINI, or Google.
