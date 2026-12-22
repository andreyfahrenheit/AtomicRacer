# Atomic Racer

A fast pseudo-3D arcade racer for the [Arduboy](https://www.arduboy.com/).
Race against the clock through night cities and snowy mountains, weave through traffic,
and risk the oncoming lane for a bigger bonus.

![Atomic Racer gameplay](docs/screenshots/gameplay.gif)

| | |
|---|---|
| ![Menu](docs/screenshots/menu.png) | ![Night city](docs/screenshots/level1_city.png) |
| ![Mountains](docs/screenshots/level2_mountains.png) | ![Game over](docs/screenshots/game_over.png) |

## Features
- 5 tracks with curves and hills; after track 5 they loop with less time.
- Two backdrops: night city and snowy mountains.
- Traffic in both directions: overtake cars for points.
- Left-lane bonus: drive fast in the oncoming lane and return to your lane to cash it in. Crash, and the bonus is gone.
- Time checkpoints for every lap, 3 lives, and a high score saved to EEPROM.

## Controls
| Button | Action |
|---|---|
| A | Accelerate (also: continue on menus) |
| B | Brake |
| ◀ / ▶ | Steer |
| ▼ in the main menu | Enter bootloader (for flashing another game) |

## Install
**Ready-made firmware:** download `AtomicRacer.hex` from [Releases](../../releases) and flash it with your usual Arduboy uploader.

**From source:**
1. Install the **Arduboy2** library in Arduino IDE (Library Manager).
2. Open `AtomicRacer/AtomicRacer.ino`, select the Arduboy board (or Arduino Leonardo) and press Upload.

> **Important:** to free up memory, the game is built with `ARDUBOY_NO_USB`, so a computer cannot reset it automatically.
> Before uploading *any* sketch over Atomic Racer, power on the Arduboy while holding **▼** (or press **▼** in the main menu).
> The screen goes blank — that is the bootloader; start the upload right away.

## Credits
- **Code:** Claude (AI by Anthropic)
- **Graphics:** YOUR_NAME
- **Original game:** Atomic Racer is an unofficial fan remake of the J2ME game *Atomic UGround* (2004) by Plutonium Software / ANDREW-LVIV.
  The track layouts, timings and game rules were recreated from the original. The mountain backdrop and the HUD digit/label font are adapted from the original game.
  This project is not affiliated with the original authors.

## License
Source code: MIT (see [LICENSE](LICENSE)). Graphics: © YOUR_NAME. Track data and assets adapted from *Atomic UGround* belong to their respective owners.

---

## Українською

**Atomic Racer** — аркадні гонки з псевдо-3D для Arduboy. Ви мчите проти часу нічним містом і засніженими горами, обганяєте трафік і ризикуєте в зустрічній смузі заради бонусу.

- 5 трас із поворотами й пагорбами; після 5-ї вони повторюються з меншим часом.
- Трафік в обидва боки, бонус за їзду зустрічною смугою, очки за обгони.
- Додатковий час за кожне коло, 3 життя, рекорд зберігається в EEPROM.

**Керування:** A — газ, B — гальмо, ◀/▶ — кермо, ▼ у меню — режим прошивки.

**Важливо:** гра зібрана без USB-стека (`ARDUBOY_NO_USB`). Щоб залити на Arduboy будь-яку іншу гру, увімкніть його із затиснутою **▼** (або натисніть **▼** у меню) і одразу запускайте завантаження.

**Автори:** код — Claude (ШІ від Anthropic), графіка — YOUR_NAME.
Неофіційний фанатський ремейк J2ME-гри *Atomic UGround* (2004, Plutonium Software / ANDREW-LVIV); траси, таймінги й правила відтворено з оригіналу.

Технічні подробиці й налаштування: [docs/DEVELOPMENT_UA.md](docs/DEVELOPMENT_UA.md).
