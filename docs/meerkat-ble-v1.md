# Hey Buddy BLE v1

Each Hey Buddy device is a BLE peripheral and GATT server. Meerkat Desktop's Buddy Bridge is the BLE central and GATT client. The Bridge subscribes to Meerkat Host state and forwards device actions over the existing Host connection. The Host is authoritative for approvals.

## GATT and connection

| Interface | UUID | Access |
| --- | --- | --- |
| Service | `a66cf7ab-0750-4f81-be98-a610a9449360` | Included in advertising |
| RX | `a66cf7ab-0750-4f81-be98-a610a9449361` | Desktop writes with response |
| TX | `a66cf7ab-0750-4f81-be98-a610a9449362` | Desktop reads protocol marker and subscribes to notifications (CCCD `0x2902`) |

1. Scan for the service UUID, select the peripheral and connect.
2. Read TX. Its static value is the ASCII byte `1`. The read requires authenticated encryption. Pairing can start as soon as the BLE connection is established. Enter the six digits shown on Buddy. The firmware uses BLE Secure Connections with MITM protection and bonding.
3. Subscribe to TX, then send `hello` on RX. Wait for Buddy's `hello` before sending state.
4. On disconnect, discard partial frames and pending BLE session state. On reconnect, repeat discovery as needed, read TX, subscribe, handshake and send a fresh snapshot. Never replay a queued physical action across a BLE reconnect.

## Framing

Each message is a compact UTF-8 JSON object followed by one LF byte (`0x0A`). The default maximum JSON length is 512 bytes before LF. When both hello frames advertise `questions: true`, the Bridge may send a questionnaire snapshot of up to 4096 bytes before LF. Serialize frames in order without interleaving bytes. Each GATT value can contain part of a frame. The Bridge can send 20-byte chunks with Write With Response, which works at the minimum ATT MTU. Buddy also emits chunks of up to 20 bytes. Buffer bytes through LF before decoding UTF-8 or parsing JSON. Raw CR and NUL are invalid in the stream. An oversized frame is discarded through the next LF.

## Messages

| Type | Direction | Fields |
| --- | --- | --- |
| `hello` | Bridge → Buddy, then Buddy → Bridge | `version`: integer `1`. Buddy's response also includes `model`: the official hardware model as 1–64 printable UTF-8 bytes. |
| `error` | Buddy → Bridge | `code`: `unsupported_version` if the requested version is unsupported. |
| `state.snapshot` | Bridge → Buddy | `revision`: increasing integer from 1 through 4294967295 within this BLE session. `state`: `idle`, `running`, `waiting_approval`, `completed`, or negotiated `waiting_question`. `text`: display string of up to 120 UTF-8 bytes. `approval_id`: required for either waiting state. |
| `action.request` | Buddy → Bridge | `request_id`: random 32-character lowercase hex ID. `approval_id`: echoed from the displayed snapshot. `decision`: `approve`, `deny`, or negotiated `answer` / `skip`. |
| `action.result` | Bridge → Buddy | `request_id`: echoed from the request. `accepted`: boolean indicating whether the Host applied the decision or the Bridge dismissed the request on this device. `text`: optional display string of up to 120 UTF-8 bytes. |
| `unpair` | Bridge → Buddy | `request_id`: 1–64 ASCII characters from `[A-Za-z0-9_-]`. |
| `unpair.result` | Buddy → Bridge | `request_id`: echoed from the request. `cleared`: whether Buddy deleted the connected computer's bond and saved current-peer record. `new_identity`: whether Buddy will use a new BLE identity after disconnecting. |
| `unpair.prepare` | Buddy → Bridge | `request_id`: 1–64 ASCII characters from `[A-Za-z0-9_-]`. Requests synchronized cleanup from the device menu. |
| `unpair.ready` | Bridge → Buddy | `request_id`: echoed from `unpair.prepare`. Allows Buddy to clear its bonds. |
| `unpair.cleared` | Buddy → Bridge | `request_id`: echoed from `unpair.ready`. Buddy cleared its bonds. The bridge can close the old transport immediately. |

Use printable text with no control characters. Approval IDs must use 1–64 ASCII characters from `[A-Za-z0-9_-]`. If the Host uses other IDs, the Bridge should issue opaque aliases and map each back to its source Host and approval. Stale or duplicate revisions are ignored. Unknown fields may be added within v1. Unknown message types are ignored.

## Forgetting a Buddy

Send `unpair` after the authenticated v1 handshake. Buddy keeps the encrypted connection open for the reply. Desktop removes its saved record and disconnects after a matching reply with `cleared: true`. A timeout, disconnect before confirmation, or `cleared: false` leaves the saved record available. Offline removal only deletes the Meerkat record.

Buddy can initiate a reset after the encrypted Meerkat handshake. On `unpair.prepare`, the bridge sends `unpair.ready`, drops its saved record for the authenticated connection, and briefly retains the old transport so the reply can be delivered. Buddy clears its bonds only after receiving a matching `unpair.ready` within five seconds on the same link. It then sends `unpair.cleared` and reboots with a new BLE identity. System Bluetooth pairings on macOS are managed in System Settings.

Buddy changes its BLE identity if the deleted bond was the last one. This allows a new passkey on the next connection even when the OS has cached credentials for the old identity. If Buddy retains its identity to preserve other computers' bonds, Desktop on Windows attempts to remove the matching system bond. On macOS, or if Windows cannot remove it, Desktop points the user to system Bluetooth settings.

## Approval round trip

```jsonl
{"type":"hello","version":1}
{"type":"hello","version":1,"model":"M5Stack StickS3 (K150)"}
{"type":"state.snapshot","revision":1,"state":"waiting_approval","approval_id":"approval_42","text":"Allow this command?"}
{"type":"action.request","request_id":"6df1ec2f571d4868ad7a12b89161c4d31","approval_id":"approval_42","decision":"approve"}
{"type":"action.result","request_id":"6df1ec2f571d4868ad7a12b89161c4d31","accepted":true,"text":"Approved"}
{"type":"state.snapshot","revision":2,"state":"running","text":"Running","running_count":2}
```

Button A approves and Button B denies the displayed request. A press that wakes the display only wakes it. Buddy waits for the result and suppresses additional presses for that request while waiting. The Bridge should send the result before replacing the displayed approval with the resulting snapshot. A replacement snapshot for a different approval or a state without an approval cancels the pending display, and late results are ignored. A rejecting result consumes the displayed request locally. If the Host still wants a decision, send a fresh snapshot with a higher revision.

The Bridge forwards `request_id` to the Host as an idempotency key. The Host validates the approval, the session and the caller, and applies that decision at most once. `accepted: true` can confirm either approval or denial. If the Host rejects the decision, send `accepted: false`. If there is no result for 15 seconds, Buddy disconnects and expects a fresh snapshot on reconnect. The Bridge should reconcile against Host state after any ambiguous outcome.

Bridge settings control the approval and completion cues independently. Both default to on. A `state.snapshot` can carry a boolean `sound` field. On `waiting_approval`, Buddy plays for a new approval unless `sound` is false. On `completed`, Buddy plays only when `sound` is true. Bridge suppresses the completion cue on the initial snapshot after connecting. Both cues use the device volume and respect mute.

For ordinary running snapshots, the Bridge includes `running_count`, the number of running sessions across connected Hosts, as an unsigned 32-bit integer. Older Bridges may omit it. Buddy stores the count separately from the display text and animation.

Buddy wakes the display for `waiting_approval` and `completed`. Ordinary `running` and `idle` snapshots update the display state without waking it or extending its idle timeout. For legacy peers, when a question needs an answer or an approval must be reviewed in Meerkat, the Bridge sends a `running` snapshot with `wake: true` and text describing the wait. These snapshots have no Buddy approval controls.

## Question groups and skip

Both peers advertise `"questions":true` in their v1 hello to enable these actions. The Bridge assigns an opaque `approval_id` to each displayed group. A `waiting_question` snapshot carries an ordered `questions` array. Each question has printable `text`, an ordered array of option labels (`options`), a `multi` flag and an `other` flag for a typed alternative. Limits are 8 questions, 16 options per question, and 120 UTF-8 bytes per prompt or label. Groups requiring typing or exceeding any limit use an empty questions array and a client handoff message.

```jsonl
{"type":"state.snapshot","revision":1,"state":"waiting_question","approval_id":"approval_1","text":"Questions","questions":[{"text":"Choose a size","options":["S","M"],"multi":false,"other":false},{"text":"Extras?","options":["Case","Cable"],"multi":true,"other":true}]}
{"type":"action.request","request_id":"6df1ec2f571d4868ad7a12b89161c4d31","approval_id":"approval_1","decision":"answer","answers":[[1],[0,1]]}
```

Buddy keeps selections locally through navigation and review. Only explicit group submission sends `answer`. The Bridge validates all zero-based indices against the current request and submits one Host operation. Selecting Other or Skip sends `decision:"skip"` without answers. The Bridge dismisses the request on that Buddy while the original client request remains pending. The same skip action applies to approvals. For a negotiated approval with just one available decision, the snapshot includes `can_approve:false` or `can_deny:false` for the unavailable action. Both fields default to true.

## Local smoke test

```sh
uv sync --locked
uv run --locked python tools/send_text.py 'Allow this command?'
uv run --locked python tools/send_text.py --questions
```

This script simulates the Bridge and Host. Try both buttons in separate runs, verify the decision printed by the tool, and check the result on the display. Use `--device 'Hey Buddy-xxxx'` to select among multiple nearby units.

## Re-pairing after a firmware upgrade

The move from Arduino-ESP32 2.x (Bluedroid) to 3.3.12 (NimBLE) changes the BLE stack and bond storage. If macOS holds a bond from the older firmware and authentication fails, forget the existing Hey Buddy entry and connect again.

## Migrating from the NUS prototype

After flashing over the older NUS text prototype, macOS can scan the new service UUID but still enumerate the old cached GATT services. If RX or TX is missing and discovery shows `6e400001-…`, forget the old Hey Buddy entry in macOS Bluetooth settings and connect again to trigger service discovery and pairing. If USB flashing verifies successfully but the StickS3 display has not returned to the Buddy home screen and there is no advertisement, power-cycle the StickS3 before retrying discovery.

On 2026-11-17, the macOS smoke test passed on StickS3 `Hey Buddy-F430` after a power cycle and removal of the old macOS pairing entry. The first connection completed the authenticated read, notification subscription and v1 handshake, then reported `approve` from A and displayed `Approve confirmed`. The script disconnected and reconnected. The second connection repeated the handshake, reported `deny` from B and displayed `Deny confirmed`.

The macOS smoke test also passed on the Arduino-ESP32 3.3.12 / NimBLE build. macOS initially reported `Peer removed pairing information` with the old Bluedroid bond. After forgetting the device and pairing again, the script received A → `approve`, disconnected, reconnected, and received B → `deny`. The script completed both result writes.

## 音量

在认证完成并收到 v1 hello 响应后，Bridge 可发送以下 JSON 帧。每帧以换行结尾。

- 读取音量：`{"type":"volume.get"}`
- 保存并应用音量：`{"type":"volume.set","volume":45}`
- 设备响应：`{"type":"volume.state","volume":45}`

音量为 0–100 的整数。非法值返回带 `error: "invalid_volume"` 的 `volume.state`。
保存失败返回当前音量和 `error: "storage_failed"`。旧版固件可能忽略音量帧。

## Agent 用量

设备在现有已认证会话上发送 `{"type":"usage.open"}`，Desktop Bridge 订阅所选 Host 的账号用量。设备在主页和 Usage 亮屏时订阅，以便在轮转前知道可用 Agent。桌面端在可用状态、用量或重置时间变化时发送 `usage.state`。设备在某个 Agent 的 Usage 页停留 500 ms 后发送 `{"type":"usage.visible","agent":"agy"}`（也支持 `codex`、`claude`）。保持可见时 Codex / Claude 每 60 秒、AGY 每 120 秒请求 Host 检查新鲜度；窗口到期 5 秒后额外检查一次。主页仅订阅。设备离开主屏或息屏时发送 `{"type":"usage.close"}`，断开 BLE 也会结束订阅。

```json
{"type":"usage.state","codex":"Codex usage\nWeek used: 15%","claude":"Claude usage\n5h used: 25%\nWeek used: 10%","codex_available":true,"claude_available":true,"sampled_at":1800000000,"codex_resets":{"weekly":1800500000},"claude_resets":{"five_hour":1800003600,"weekly":1800400000}}
```

`codex` 和 `claude` 文本各最多 120 字节。存在的套餐窗口以 `5h used: …%` 或 `Week used: …%` 分行表示。`sampled_at` 为 Bridge 发送时的 Unix 秒，`codex_resets` 和 `claude_resets` 中的 `five_hour` 与 `weekly` 为窗口重置的 Unix 秒。未知的重置时间省略。`codex_available` 和 `claude_available` 为必传字段。值为 `true` 时显示对应 Agent，`false` 时隐藏，`null` 时表示正在读取并保留已知用量。AGY 使用单独的可选消息，以保持每条普通帧在 512 字节内。

```json
{"type":"usage.agy","agy":"AGY quota left\nClaude / GPT\n5h 80%  7d 90%\nGemini\n7d 65%","agy_available":true,"sampled_at":1800000000,"agy_resets":[1800003600,null,1800500000]}
```

`agy` 是最多 120 字节的单页文本，百分比表示各模型组的剩余额度。`agy_available` 同样接受 true、false 和 null。可选的 `agy_resets` 与文本中的窗口逐项对应，值为重置时间（Unix 秒），未知项填 `null`。设备使用同帧的 `sampled_at` 与本地经过时间计算倒计时；没有时间信息时仅显示额度。旧版 Bridge 只发送 `usage.state`。所有 Agent 都不可用时，固件显示一张不可用提示页。

## 输入绑定

当前固件采用固定的 A、B、Menu 和 PWR 映射。A 轮转主页和可用的 Agent 用量页，B 在用量页内切换 Agent。Menu 打开设备菜单，四键设备再次按 Menu 回到原画面。选择菜单里的 Back 返回主页。以下消息为旧客户端保留。

旧手势绑定数据支持甩动、A 单击、A 双击、B 单击和 B 双击，编码依次为 0–4。打开用量、切换 Agent、退出用量三个动作各占一个字节，从最低字节到最高依次排列，最高的第四字节为 0。三个值必须互不相同。默认值为 262912（0x040300）。审批快捷键及 B 长按开启限时配对、A+B 长按重置配对是独立的设备交互。

- 读取：`{"type":"bindings.get"}`
- 保存：`{"type":"bindings.set","bindings":262912}`
- 设备确认：`{"type":"bindings.state","bindings":262912}`

无效设置或保存失败时，设备返回当前绑定及 `"error":true`。保存的旧绑定仍会在重启时读回。


## 切换电脑

设备同一时间只接纳一台当前电脑，并在受信任会话成功建立后记录对端的 BLE 身份。通过 **Menu → Bluetooth → Pair new computer** 断开当前电脑并打开 60 秒配对窗口。窗口内拒绝原电脑，其他电脑完成 BLE 认证后成为新的当前电脑。切换保留旧配对，超时恢复原电脑。通过 **Menu → Bluetooth → Clear pairings** 选择 **Clear & restart** 可撤销所有配对、清除当前电脑并轮换设备 BLE 身份。
