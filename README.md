```markdown
# 🦖 Raylib Dino Runner (WIP)

> ⚠️ **Work in Progress**  
> This project is actively being developed. Core mechanics are functional, but features are still being added and refined.

A C/Raylib clone of the Chrome Dino game with extended mechanics: a persistent coin economy, an in-game extra life shop, smooth day/night transitions, and ducking. Built as a learning project to explore game loops, state management, and incremental difficulty.

## 🎮 Current Features

- **Jump & Duck**: `Space`/`Up` to jump, `Down`/`S` to duck (reduces hitbox height)
- **Coin Collection**: Coins spawn at varying heights; collected coins persist across deaths
- **Extra Life Shop**: Press `B` on the Game Over screen to spend coins and revive mid-run
- **Day/Night Cycle**: Smooth color blending every 500 points using `ColorLerp`
- **Progressive Difficulty**: Scroll speed increases with score, capped at `MAX_SPEED`
- **State Machine**: Clean `MENU → PLAYING → GAME_OVER` flow with shop integration
- **Object Pooling**: Fixed-size arrays for obstacles and coins to avoid runtime allocation

## 🛠️ Build

### Linux / macOS
```bash
gcc dino.c -o dino -lraylib -lm -lpthread -ldl -lrt -lX11
./dino
```

### Windows (MinGW)
```bash
gcc dino.c -o dino.exe -lraylib -lopengl32 -lgdi32 -lwinmm
./dino.exe
```

## 🕹️ Controls

| Key             | Action                          |
|-----------------|---------------------------------|
| `Space` / `Up`  | Jump (also starts game / restarts) |
| `Down` / `S`    | Duck (ground only)              |
| `Enter`         | Restart after Game Over         |
| `B`             | Buy Extra Life (Game Over only) |

## 📋 Planned / TODO

- [ ] Sprite-based rendering (replace colored rectangles)
- [ ] Sound effects (jump, coin collect, death, purchase)
- [ ] High-score persistence to disk
- [ ] Flying/bird obstacles requiring ducking
- [ ] Animated dino (run/jump/duck frames)
- [ ] Particle effects on coin collection
- [ ] Mobile/touch input support
- [ ] Configurable difficulty presets

## ⚙️ Tunable Constants

All gameplay parameters are `#define`d at the top of `dino.c`:

| Constant           | Description                        | Default |
|--------------------|------------------------------------|---------|
| `BASE_SPEED`       | Starting scroll speed              | 6.0     |
| `MAX_SPEED`        | Speed cap                          | 16.0    |
| `JUMP_VELOCITY`    | Initial upward impulse             | -15.0   |
| `GRAVITY`          | Downward acceleration per frame    | 1.0     |
| `CYCLE_SCORE`      | Points between day/night flips     | 500     |
| `NIGHT_FADE_SPEED` | Day↔Night blend rate (per second)  | 0.5     |
| `EXTRA_LIFE_COST`  | Coins needed to buy a revive       | 50      |
| `MAX_OBSTACLES`    | Obstacle pool size                 | 8       |
| `MAX_COINS`        | Coin pool size                     | 6       |

## 📄 License

MIT License. See [LICENSE](LICENSE).

## 🙏 Acknowledgments

- [Raylib](https://www.raysan5.com/raylib/) by Ramon Santamaria
- Original concept inspired by Google Chrome's offline dinosaur game
```
