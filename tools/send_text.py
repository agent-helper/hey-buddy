"""Simulate a Meerkat Bridge and Host for a physical approval request or question group."""
import argparse
import asyncio
import json
import uuid
import sys
from typing import cast

from bleak import BleakClient, BleakScanner

SERVICE = "a66cf7ab-0750-4f81-be98-a610a9449360"
RX = "a66cf7ab-0750-4f81-be98-a610a9449361"
TX = "a66cf7ab-0750-4f81-be98-a610a9449362"

async def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    _ = parser.add_argument("text", nargs="?", default="Hello, Buddy! 你好！")
    _ = parser.add_argument("--device", help="Exact advertised name, if multiple buddies exist")
    _ = parser.add_argument("--idle-seconds", type=int, default=0,
                            help="Wait on the authenticated BLE connection before sending approval")
    _ = parser.add_argument("--questions", action="store_true",
                            help="Exercise a single-choice and a multiple-choice question together")
    args = parser.parse_args()
    text = cast(str, args.text)
    selected_device = cast(str | None, args.device)
    idle_seconds = cast(int, args.idle_seconds)
    if idle_seconds < 0:
        parser.error("--idle-seconds must be non-negative.")
    if not text or len(text.encode("utf-8")) > 120 or not text.isprintable():
        parser.error("Use printable text of 1–120 UTF-8 bytes.")
    print("Scanning for Hey Buddy…", flush=True)
    found = await BleakScanner.discover(timeout=8, return_adv=True, service_uuids=[SERVICE])
    matches = [device for device, adv in found.values()
               if (adv.local_name or "").startswith("Hey Buddy-")
               and (not selected_device or adv.local_name == selected_device)]
    if len(matches) != 1:
        names = [d.name for d in matches]
        raise RuntimeError(f"Expected one device; found {names}. Use --device NAME if needed.")
    device = matches[0]
    print(f"Connecting to {device.name}. Enter the screen's code if macOS asks to pair.", flush=True)
    async with BleakClient(device, timeout=90) as client:
        version = await asyncio.wait_for(client.read_gatt_char(TX), timeout=90)
        print("Authenticated TX read complete.", flush=True)
        if version != b"1":
            raise RuntimeError(f"Unexpected protocol marker: {version!r}")

        incoming: asyncio.Queue[dict] = asyncio.Queue()
        buffer = bytearray()

        def on_notify(_characteristic, chunk: bytearray) -> None:
            buffer.extend(chunk)
            while b"\n" in buffer:
                line, _, tail = buffer.partition(b"\n")
                buffer[:] = tail
                incoming.put_nowait(json.loads(line))

        async def send(message: dict) -> None:
            frame = json.dumps(message, ensure_ascii=False, separators=(",", ":")).encode()
            if len(frame) > 512:
                raise ValueError("Frame exceeds 512 bytes")
            frame += b"\n"
            for offset in range(0, len(frame), 20):
                await client.write_gatt_char(RX, frame[offset:offset + 20], response=True)

        await client.start_notify(TX, on_notify)
        print("Subscribed to TX notifications.", flush=True)
        await send({"type": "hello", "version": 1, "questions": True})
        print("Sent v1 hello. Waiting for Buddy.", flush=True)
        hello = await asyncio.wait_for(incoming.get(), timeout=10)
        model = hello.get("model")
        if (
            hello.get("type") != "hello"
            or hello.get("version") != 1
            or not isinstance(model, str)
            or not (1 <= len(model.encode("utf-8")) <= 64)
            or not model.strip()
            or any(ord(char) < 0x20 or 0x7F <= ord(char) <= 0x9F for char in model)
        ):
            raise RuntimeError(f"Unexpected handshake: {hello}")
        print(f"Buddy model: {model}", flush=True)
        if idle_seconds:
            print(f"Waiting {idle_seconds} seconds on the same BLE connection.", flush=True)
            await asyncio.sleep(idle_seconds)
            if not client.is_connected:
                raise RuntimeError("Buddy disconnected during the idle wait.")
        approval_id = uuid.uuid4().hex
        snapshot = {"type": "state.snapshot", "revision": 1, "state": "waiting_approval",
                    "text": text, "approval_id": approval_id}
        decisions = {"approve", "deny"}
        if hello.get("questions") is True:
            decisions.add("skip")
        if args.questions:
            if "skip" not in decisions:
                raise RuntimeError("Buddy firmware does not support question groups.")
            decisions = {"answer", "skip"}
            snapshot.update(state="waiting_question", questions=[
                {"text": "Choose a size", "options": ["Small", "Large"], "multi": False, "other": False},
                {"text": "Choose extras", "options": ["Case", "Cable"], "multi": True, "other": True},
            ])
        await send(snapshot)
        print("Use the device controls to respond or skip.", flush=True)
        async with asyncio.timeout(120):
            action = await incoming.get()
            while action.get("type") in ("usage.open", "usage.close"):
                action = await incoming.get()
        decision = action.get("decision")
        if (action.get("type") != "action.request" or action.get("approval_id") != approval_id
                or decision not in decisions or not action.get("request_id")):
            raise RuntimeError(f"Unexpected action: {action}")
        if decision == "answer":
            answers = action.get("answers")
            if (not isinstance(answers, list) or len(answers) != 2
                    or not all(isinstance(row, list) and row and
                               all(type(index) is int and index in (0, 1) for index in row)
                               and len(set(row)) == len(row) for row in answers)
                    or len(answers[0]) != 1):
                raise RuntimeError(f"Invalid answer group: {answers}")
        print(f"Simulated Bridge received: {action}", flush=True)
        await send({"type": "action.result", "request_id": action["request_id"],
                    "accepted": True, "text": f"{decision.title()} confirmed"})
        await asyncio.sleep(3)

if __name__ == "__main__":
    try:
        asyncio.run(main())
    except (Exception, KeyboardInterrupt) as exc:
        print(f"BLE send failed: {type(exc).__name__}: {exc}", file=sys.stderr)
        sys.exit(1)
