import re, sys
dis = open(sys.argv[1]).read().splitlines()
print("non-ins:", [l for l in dis if l.strip() and not re.match(r"^\s*[0-9a-f]+:\s", l)][:6])
print("chord_block:", [l.strip()[:90] for l in dis if "chord_block" in l][:6])
print("delay_block:", [l.strip()[:90] for l in dis if "delay_block" in l][:4])
print("tanh/sin_t/env:", [l.strip()[:90] for l in dis if re.search(r"<\s*(sin_t|env_tick|tanh_a|blep|saw|va|rd|fm_\w+|clampf|soft)\s*:", l)][:12])
