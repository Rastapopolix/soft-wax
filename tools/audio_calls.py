# Which functions are in .audio_text, and what each of them calls (diagnostic): melodee.dis -> stdout
import re, sys
dis = open(sys.argv[1]).read().splitlines()
cur = None; calls = {}; addr = {}; size = {}
heads = [l for l in dis if l.rstrip().endswith(">:")][:2]
print("sample heads:", heads)
for line in dis:
    m = re.match(r"^\s*([0-9a-f]+)\s+<([^>:]+?)\s*(?::[^>]*)?>:\s*$", line)
    if m:
        cur = m.group(2).strip(); addr[cur] = int(m.group(1), 16); calls.setdefault(cur, set()); size[cur] = 0; continue
    if cur and re.match(r"^\s*[0-9a-f]+:", line):
        size[cur] += 1
        if "\tcall" in line or "\tjump" in line or "\tgoto" in line:
            t = re.search(r"<\s*([^ :>]+)\s*:\s*([0-9a-f]+)", line)
            if t and t.group(1) != cur: calls[cur].add(f"{t.group(1)}@{t.group(2)}")
hot = [f for f in addr if re.search(r"chord|delay|tick|reverb|chorus|tape|engine|app_audio|audio_block|sin_t|env_tick|blep|saw|tanh|fm_", f)]
for f in sorted(hot, key=lambda f: addr[f]):
    print(f"{f} @ {addr[f]:#x} ({size[f]} ins) calls: {', '.join(sorted(calls[f])) or '-'}")
