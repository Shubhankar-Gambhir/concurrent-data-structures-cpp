# make_listings.py -- Compiler Explorer listings for the locking post, plus a round-trip
# check of every short link. Run from this directory: python3 -I make_listings.py
# Writes <level>.request.json / .response.json / .roundtrip.json, summary.json, and the
# self-contained source lock_compare.cpp (ranked_mutex.hpp pasted in front of
# ../../../locking/examples/codegen_probe.cpp's two functions).
import json, re, urllib.request

hdr = open("../../../locking/ranked_mutex.hpp").read()
probe = open("../../../locking/examples/codegen_probe.cpp").read()
src = hdr + "\n" + probe.split('#include "../ranked_mutex.hpp"\n', 1)[1]
open("lock_compare.cpp", "w").write(src)

FILTERS = {"intel": False, "directives": True, "commentOnly": True, "labels": True,
           "demangle": True, "libraryCode": True}
BASE = "-std=c++17 -falign-functions=64 -falign-loops=64"
LEVELS = {"O2-release": f"{BASE} -O2 -DNDEBUG", "O3-release": f"{BASE} -O3 -DNDEBUG",
          "O3-checked": f"{BASE} -O3"}

def call(url, body=None):
    req = urllib.request.Request(url, data=json.dumps(body).encode() if body else None,
                                 headers={"Content-Type": "application/json", "Accept": "application/json"})
    return json.load(urllib.request.urlopen(req, timeout=90))

def bodies(asm):
    out, cur = {}, None
    for line in (l["text"] for l in asm):
        m = re.match(r"^(\w[\w:<> ,]*)\(.*\):$", line)
        if m:
            cur = m.group(1); out[cur] = []; continue
        if cur and line.strip():
            out[cur].append(re.sub(r"\.L\d+", ".L", line.strip()))
    return out

summary = {}
for name, opts in LEVELS.items():
    req = {"source": src, "compiler": "g134", "lang": "c++", "allowStoreCodeDebug": True,
           "options": {"userArguments": opts, "filters": FILTERS, "compilerOptions": {},
                       "tools": [], "libraries": []}}
    resp = call("https://godbolt.org/api/compiler/g134/compile", req)
    state = {"sessions": [{"id": 1, "language": "c++", "source": src,
                           "compilers": [{"id": "g134", "options": opts, "filters": FILTERS}]}]}
    link = call("https://godbolt.org/api/shortener", state)["url"]
    # round trip: fetch the link's stored state back and recompile exactly that
    info = call("https://godbolt.org/api/shortlinkinfo/" + link.rsplit("/", 1)[1])
    s0 = info["sessions"][0]; c0 = s0["compilers"][0]
    rt = call(f"https://godbolt.org/api/compiler/{c0['id']}/compile",
              {"source": s0["source"], "compiler": c0["id"], "lang": "c++",
               "options": {"userArguments": c0["options"], "filters": c0["filters"]}})
    for suffix, obj in (("request", req), ("response", resp), ("roundtrip", rt)):
        json.dump(obj, open(f"{name}.{suffix}.json", "w"), indent=1)
    b = bodies(resp["asm"])
    summary[name] = {
        "options": opts, "link": link, "code": resp["code"],
        "roundtrip_same_source_and_options": s0["source"] == src and c0["options"] == opts,
        "roundtrip_code": rt["code"],
        "roundtrip_identical_asm": [l["text"] for l in rt["asm"]] == [l["text"] for l in resp["asm"]],
        "with_std": b.get("with_std", []), "with_ranked": b.get("with_ranked", []),
        "identical_bodies": b.get("with_std") == b.get("with_ranked"),
    }
    s = summary[name]
    print(f"{name}: {link} code={s['code']} rt={s['roundtrip_code']} rt_same={s['roundtrip_same_source_and_options']} "
          f"rt_asm={s['roundtrip_identical_asm']} std={len(s['with_std'])} ranked={len(s['with_ranked'])} "
          f"identical={s['identical_bodies']}")
json.dump(summary, open("summary.json", "w"), indent=1)
