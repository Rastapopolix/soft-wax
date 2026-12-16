# Which functions are in .audio_text, and what each of them calls (diagnostic): melodee.dis -> stdout
import re, sys
dis = open(sys.argv[1]).read().splitlines()
syms = open(sys.argv[2]).read() if len(sys.argv) > 2 else ""
cur = None; calls = {}; addr = {}
for line in dis:
    m = re.match(r"^([0-9a-f]{8}) <(.+)>:$", line)
    if m:
        cur = m.group(2); addr[cur] = int(m.group(1), 16); calls.setdefault(cur, set()); continue
    if cur and re.search(r"\b(call|jal|bl|calls?)\b", line):
        t = re.search(r"<([^>+]+)", line)
        calls[cur].add(t.group(1) if t else line.split("\t")[-1].strip()[:60])
hot = [f for f in addr if re.search(r"chord_block|delay_block|tick|reverb_block|chorus_block|tape_block|engine_block|app_audio_block|audio_block", f)]
for f in sorted(hot, key=lambda f: addr[f]):
    print(f"{f} @ {addr[f]:#010x} calls: {', '.join(sorted(calls[f])) or '-'}")
sample = [l for l in dis if "\tcall" in l or " call" in l][:3]
print("sample call lines:", sample)
