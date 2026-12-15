# Demo 1 Arduino code：明天怎么用 🌱

一共两个程序：
- `emg_step2_plot/emg_step2_plot.ino` 是 **Step 2** 用的，只看数字，完全安全
- `emg_click/emg_click.ino` 是 **Step 3 + 4** 用的，同一个文件，只改最上面一行就能切换

> Arduino IDE 要求 `.ino` 文件放在**同名文件夹**里，所以每个程序都有自己的文件夹，直接打开 `.ino` 就行。

---

## ⚠ 开始之前（P0，先保护 Arduino）
A0 只能接受 **0 ~ 5 V**。你们的电路是 ±12 V 供电，如果 rectifier 没修好，信号可能是负的，或者超过 5 V，会损坏 Leonardo。
所以**接 A0 之前**，先用示波器确认 TP5 的信号：
- 放松时接近 0 V
- 用力时往上鼓，但**一直是正的、不超过 5 V**

确认没问题再接线：TP5 → A0，电路 GND → Arduino GND（**共地一定要接**，不然读数会乱跳）。

---

## Step 2：看曲线
1. 打开 `emg_step2_plot.ino`，Tools → Board 选 **Arduino Leonardo**，Port 选对应的口，点 Upload。
2. Tools → **Serial Plotter**，右下角波特率选 **115200**。
3. 放松几秒，再用力几秒。
4. 📝 记到 logbook：放松时大概 ___，用力时大概 ___。
   - 如果用力和放松差别很小（比如只差 10~20），说明信号太弱，先查电极和 gain。
   - 如果曲线正负乱跳、很毛躁，说明 rectifier 或 smoothing 还有问题。

## Step 3：只打印，不点击（DRY_RUN = true）
1. 打开 `emg_click.ino`，确认第一个设置是 `const bool DRY_RUN = true;`
2. Upload，然后打开 **Serial Monitor**（波特率 115200）。
3. 看到提示后，在输入框打任意字母，按 Enter，开始校准：
   - Phase A：倒数 3-2-1 后**完全放松 3 秒**
   - Phase B：倒数 3-2-1 后**用最大力 3 秒**
   - 屏幕会显示 rest、max、ON threshold、OFF threshold，📝 都记下来
4. 收缩一次，应该只出现一次 `CLICK #1`，放松时出现 `release`。板子上的小 LED 也会跟着亮灭。
5. 检查三件事：
   - 收缩一次是不是**只打印一次** CLICK？
   - 一直用力，会不会**连续打印**？（不应该）
   - 放松的时候会不会**自己冒出** CLICK？（不应该）
6. 想重新校准：在 Serial Monitor 打 `c`，按 Enter。

想看曲线？把 `SHOW_PLOT` 改成 `true`，再用 Serial Plotter。会看到 env（信号）、ON 线、OFF 线和 state（方波，高 = 正在用力）。

## Step 4：打开真正的鼠标（DRY_RUN = false）
1. **先不要接 pin 2 的线**。
2. 把 `DRY_RUN` 改成 `false`，Upload，Serial Monitor 里按 Enter，做一次校准。
3. 这时候打印的是 `(pin 2 not on GND, mouse disabled)`，鼠标还不会动，这是正常的。
4. 准备好了，用一根杜邦线把 **pin 2 接到 GND**，这时收缩才会真的点击。
5. 🆘 **万一鼠标乱点：直接拔掉 pin 2 那根线**，鼠标立刻停，按住的键也会松开。
   - 如果还是没法操作，就拔掉 USB。重新上传时，可以先按住 Leonardo 的 reset 按钮，点 Upload，看到 "Uploading..." 再松开。

---

## 这个 code 是怎么工作的（一步一步）
1. **读信号**：每 10 ms 用 `analogRead(A0)` 读一次，得到 0~1023 的数（0 V ~ 5 V）。
2. **再平滑一点**：`env = env + 0.3 × (新读数 − env)`。这叫 exponential moving average，可以把小抖动磨平。`SMOOTH` 越小越平滑，但反应越慢。
3. **校准**：放松 3 秒取平均 = rest；用力 3 秒取最高 = max。
   `ON = rest + 30% × (max − rest)`，`OFF = rest + 15% × (max − rest)`。
   如果 max 和 rest 差不到 30，程序会提示你检查电路，并自动重新校准。
4. **Hysteresis（迟滞）**：信号高过 ON 才算"用力"，低过 OFF 才算"放松"。中间那段不改变状态，所以信号在阈值附近抖动时不会连点。
5. **Edge detection（边沿检测）**：程序用 `active` 记住"现在是不是在用力"。只有在**状态改变的那一瞬间**才做动作：放松→用力 时 `Mouse.press`，用力→放松 时 `Mouse.release`。所以一直用力也只算一次点击。
   （用 press/release 而不是 click 的好处：以后想做"按住拖动"也能用。）
6. **总开关**：pin 2 用 `INPUT_PULLUP`，没接线时读到 HIGH = 鼠标关；接 GND 读到 LOW = 鼠标开。每一轮 loop 都检查，线一拔就马上松开鼠标。

## 可以调的参数（都在文件最上面）
| 参数 | 默认 | 什么时候改 |
|---|---|---|
| `ON_PERCENT` | 0.30 | 很难触发 → 调低（0.25）；容易误触 → 调高（0.40） |
| `OFF_PERCENT` | 0.15 | 一次收缩出现两个 CLICK → 调低，让两条线拉开 |
| `SMOOTH` | 0.3 | 信号毛躁 → 调小（0.15）；反应太慢 → 调大（0.5） |
| `MIN_RANGE` | 30 | 信号本来就小但很稳定，可以调低一点 |

每改一个参数，在 logbook 记一笔：改了什么、为什么、效果怎样。这就是之后 Go / No-Go 比较数据的 "Setting"。

## 我没能做的事（诚实说明）
这里的环境下载不了 Arduino 的编译工具，所以我**没能实际编译**这两个文件，只是逐行检查过。如果 Upload 时报错，把红色的错误信息截图或复制给我，我们一起看 😊
