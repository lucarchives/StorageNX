<div align="center">

<img src="docs/logo.png" width="128" alt="StorageNX logo: a folder filling up with cyan liquid">

# StorageNX

**See what fills your Nintendo Switch SD card, then clean it up from the console.**

[Download](../../releases/latest) · [Features](#features) · [Controls](#controls) · [Build](#build) · [Français](README.fr.md)

<img src="docs/files.png" width="820" alt="StorageNX file browser, with folders sorted by size">

</div>

StorageNX is a homebrew file manager that puts sizes first. Every folder, game and homebrew shows how much space it takes, and you can copy, move, rename or delete files without removing the card.

> [!WARNING]
> There is no recycle bin: deleting is permanent. Back up your saves and important files first.

## Features

- **File browser** with the size of every folder, shown as a gauge
- **Sizes kept between launches**: the whole card is read once, then again only when you choose **Refresh sizes**
- **Copy, move, rename, delete, create folders**, with multiple selection
- **Games**: space used by each installed game, split into base game, updates and DLC. Delete one or several games, or only the updates and DLC you choose
- **Homebrew**: space used by each app in the `switch` folder
- **Search** by name across the whole card, ignoring case and accents
- **Largest files**: the 100 biggest files on the card, whatever folder they are in
- **Clean up**: hidden macOS and Windows files, crash reports and empty folders
- **Find duplicates**: files of 1 MB or more, compared byte by byte
- **Corrupted files**: reads every file and lists the unreadable, incomplete or damaged ones
- **Sort and filter** by size, name or file type
- **Preview** of images (JPEG, PNG) and text files
- **Buttons and touch screen**
- **English, French and Spanish**, following the console language (English for all others)

| | |
|---|---|
| ![Installed games sorted by size](docs/games.png) | ![Tools screen](docs/tools.png) |
| ![The largest files on the card](docs/largest-files.png) | ![Sort and filter window](docs/sort-and-filter.png) |
| ![Actions menu](docs/actions.png) | ![Progress of a duplicate search](docs/duplicates.png) |
| ![Updates and DLC of a game](docs/updates-and-dlc.png) | ![Several games selected](docs/multi-select.png) |

<sub>Screenshots use made-up files and games.</sub>

## Install

You need a Switch that already runs homebrew, for example with [Atmosphère](https://github.com/Atmosphere-NX/Atmosphere).

1. Download `StorageNX.zip` from the [latest release](../../releases/latest) and unzip it.
2. Open the `switch` folder on your SD card and copy the `StorageNX` folder into it. Do not replace the `switch` folder itself.
3. Run **StorageNX** from the homebrew menu.

## Controls

| Button | Action |
|---|---|
| L / R | Switch between Files, Games, Homebrew and Tools |
| A | Open a folder, preview a file, list the updates and DLC of a game, confirm |
| B | Parent folder, close, cancel |
| X | Actions: copy, move, paste, rename, new folder, delete, refresh sizes, select all. For games and homebrew: delete, select all |
| Y | Select several files, games, homebrew, updates or DLC |
| − | Sort and filter |
| ZL / ZR, left / right | Previous / next page |
| + | Quit |

On the touch screen, tap a row to select it and tap it again to open it. Tap its icon to tick it, and drag to scroll.

## Folder sizes

The first launch reads the whole card. StorageNX then keeps the sizes in `switch/StorageNX/sizes.txt` and follows its own changes. If you change files from a computer or another app, opening a folder corrects that folder, but not what changed deeper inside it. To read everything again, press X in Files and choose **Refresh sizes**.

## Corrupted files

This tool reads every file in full, so it can take a long time on a full card. Small files are checked first, and pressing B stops the check but keeps what was found.

- **All files**: finds those the card can no longer read.
- **ZIP and PNG**: checksums are verified, so a single changed byte is found. Encrypted and ZIP64 archives are only read.
- **NRO, OVL, NSP, NSZ, XCI, XCZ, 7z, JPEG, WebP, MP4, MOV, M4A**: finds incomplete files and damaged headers, but not every changed byte.
- **Other formats**, such as ROMs and saves: only read errors are found.

A file in use by the system may be listed as unreadable. Installed games are not checked: use the console's own check instead (on the game, press +, then **Manage Software** and **Check for Corrupt Data**). StorageNX cannot repair files. If many are listed, back up the card and test it on a computer.

## Known limit: accents in file names

The Switch system does not list files whose names contain accents, Japanese or other non-ASCII characters. This [affects all homebrew](https://github.com/switchbrew/libnx/issues/90), and StorageNX cannot see these files either:

- Their size is not counted, and copying a folder leaves them out. Moving a folder keeps them.
- StorageNX never deletes them. A folder that contains some cannot be deleted from the console, and a message tells you why.
- A folder that looks empty may contain some. Use a computer to rename or delete these files.

## Safety

- Pasting never overwrites anything. If the name is taken, the new item is called `name (2)`.
- A cancelled or failed copy is removed.
- Deleting always asks first. System folders such as `Nintendo`, `emuMMC` and `atmosphere` show a warning and need X instead of A.
- The tools never delete anything by themselves: you review the list, then confirm.
- Largest files, Clean up, Find duplicates and Corrupted files skip the `Nintendo` and `emuMMC` folders.
- Deleting a game also deletes its updates and DLC. You need X to confirm, and save data is kept.
- When you delete several games, StorageNX stops at the first error and tells you which game caused it.
- Deleting a homebrew deletes its folder in `switch`. Files that it keeps elsewhere on the card stay there.
- After an update is deleted, the game goes back to its original version, and recent save data may no longer load. StorageNX never touches save data.
- If deleting an update or DLC fails before its files are deleted, StorageNX tries to put everything back as it was. Close the game first: StorageNX refuses to change a game that is running.

## Build

Install [devkitPro](https://devkitpro.org/wiki/Getting_Started) with the Switch tools and libraries:

```bash
sudo dkp-pacman -S switch-dev switch-sdl2 switch-sdl2_ttf switch-libjpeg-turbo switch-libpng
```

```bash
./build.sh
```

The app is created in `dist/StorageNX/`, along with `dist/StorageNX.zip`.

## Tests

The file operations and the interface are tested on macOS, with the Xcode command line tools and Python 3:

```bash
tests/mac/run.sh screens
```

This uses a temporary folder as a fake SD card and saves an image of each screen in `screens/`. See [CONTRIBUTING.md](CONTRIBUTING.md) for the project layout and how to add a language.

## Credits

Made by **lucarchives**. The look is inspired by OQB Updater.

Built with [libnx](https://github.com/switchbrew/libnx), [SDL2](https://www.libsdl.org) and [devkitPro](https://devkitpro.org). Fonts: [Bebas Neue](https://github.com/dharmatype/Bebas-Neue) and [Instrument Sans](https://github.com/Instrument/instrument-sans).

## License

StorageNX is released under the [MIT License](LICENSE). The libraries and fonts it includes keep their own licenses, listed in [THIRD-PARTY-LICENSES.txt](THIRD-PARTY-LICENSES.txt).

StorageNX is not affiliated with or endorsed by Nintendo. Nintendo Switch is a trademark of Nintendo.
