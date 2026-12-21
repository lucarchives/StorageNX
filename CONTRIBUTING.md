# Contributing

Bug reports, translations and pull requests are welcome. For a large change, please open an issue first.

Comments in the code and the names of the Mac interface tests are in French. Issues and pull requests are fine in English or French.

## Layout

| Path | Content |
|---|---|
| `source/core/` | File operations, size index, search tools, translations. No drawing. |
| `source/app.cpp` | Interface: state, input and screens |
| `source/main.cpp` | Switch side: SDL drawing, buttons, touch, keyboard, installed games |
| `tests/ops.hpp` | Checks of the file operations |
| `tests/mac/` | macOS tests, with a CoreGraphics version of the drawing functions |

## Before a pull request

1. Run `tests/mac/run.sh`, then `SAN=thread tests/mac/run.sh`. Both must end with `0 failed`.
2. Run `./build.sh`. It must finish without warnings.
3. If you changed anything that writes to the card, try it on a console with files that you can lose.

To refresh the README screenshots, run `MAIN=screenshots tests/mac/run.sh docs`.

## Translations

All texts are in `source/core/lang.cpp`, one line per text, with French as the key. To add a language:

1. Add it to `enum Lang` in `source/core/lang.hpp`.
2. Add a column to `TABLE` in `source/core/lang.cpp`. Keep each `{}`, in the same order.
3. Select it in `readLanguage()` in `source/main.cpp`.
4. Update the number of columns in `tests/lang.py`, which checks that no text is missing.
