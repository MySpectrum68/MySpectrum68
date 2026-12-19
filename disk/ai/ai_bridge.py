#!/usr/bin/env python3
import sys, os, json, zlib, struct, base64, urllib.request

SANDBOX_DIR = os.path.dirname(os.path.abspath(__file__))
DISK_DIR    = os.path.join(SANDBOX_DIR, "disk") if os.path.isdir(os.path.join(SANDBOX_DIR, "disk")) else SANDBOX_DIR

def load_cfg():
    cfg = {
        "URL": "https://openrouter.ai",
        "MODEL": "deepseek/deepseek-r1:free",
        "KEY": "",
        "SYSTEM": "You are an expert programmer for MySpectrum68 (Motorola 68000, Sinclair ZX Spectrum 48K/128K + QL BASIC). Reply concisely in Russian and put BASIC code inside ```basic ... ``` blocks."
    }
    p = os.path.join(DISK_DIR, "AI.CFG")
    if os.path.exists(p):
        with open(p, "r", encoding="utf-8", errors="ignore") as f:
            for line in f:
                line = line.strip()
                if "=" in line and not line.startswith("#"):
                    k, v = line.split("=", 1)
                    cfg[k.strip().upper()] = v.strip()
    if not cfg["URL"].endswith("/chat/completions"):
        cfg["URL"] = cfg["URL"].rstrip("/") + "/api/v1/chat/completions"
    return cfg

def raw_to_png_b64(fb_path, pal_path):
    with open(fb_path, "rb") as f: fb = f.read(640 * 480)
    with open(pal_path, "rb") as f: pal = f.read(256 * 3)
    if len(fb) < 640 * 480 or len(pal) < 768:
        return None
    raw_rows = bytearray()
    for y in range(480):
        raw_rows.append(0)
        row = fb[y*640:(y+1)*640]
        for px in row:
            off = px * 3
            raw_rows.extend(pal[off:off+3])
    def chunk(tag, data):
        return struct.pack(">I", len(data)) + tag + data + struct.pack(">I", zlib.crc32(tag + data) & 0xFFFFFFFF)
    ihdr = struct.pack(">IIBBBBB", 640, 480, 8, 2, 0, 0, 0)
    png = b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", ihdr) + chunk(b"IDAT", zlib.compress(bytes(raw_rows), 6)) + chunk(b"IEND", b"")
    return base64.b64encode(png).decode("ascii")

def main():
    if len(sys.argv) < 3:
        sys.exit(1)
    req_path, resp_path = sys.argv[1], sys.argv[2]
    with_scr = (len(sys.argv) >= 5 and sys.argv[3] == "1")
    with open(req_path, "rb") as f:
        prompt = f.read().decode("cp866", errors="ignore").strip()

    cfg = load_cfg()
    user_content = prompt
    if with_scr and len(sys.argv) >= 6:
        b64 = raw_to_png_b64(sys.argv[4], sys.argv[5])
        if b64:
            user_content = [
                {"type": "text", "text": prompt},
                {"type": "image_url", "image_url": {"url": f"data:image/png;base64,{b64}"}}
            ]

    payload = {
        "model": cfg["MODEL"],
        "messages": [
            {"role": "system", "content": cfg["SYSTEM"]},
            {"role": "user", "content": user_content}
        ]
    }
    headers = {"Content-Type": "application/json", "User-Agent": "MySpectrum68/1.0"}
    if cfg["KEY"]:
        headers["Authorization"] = f"Bearer {cfg['KEY']}"

    try:
        req = urllib.request.Request(cfg["URL"], data=json.dumps(payload).encode("utf-8"), headers=headers)
        with urllib.request.urlopen(req, timeout=30) as r:
            data = json.loads(r.read().decode("utf-8", errors="ignore"))
        text = data["choices"][0]["message"]["content"]
    except Exception as e:
        text = f"AI Error: {e}\nCheck disk/AI.CFG (URL, MODEL, KEY)."

    with open(resp_path, "wb") as f:
        f.write(text.encode("cp866", errors="replace"))

if __name__ == "__main__":
    main()
