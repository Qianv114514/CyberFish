"""Drive the actual preview executable. All saved data belongs to a fresh test root."""
from pathlib import Path
import subprocess
import sys
from tempfile import TemporaryDirectory

exe = Path(sys.argv[1]).resolve()
base = Path(sys.argv[2]).resolve()
reef, ocean, bed, moon = "reef_tropical", "open_pacific", "benthic_indopacific", "jellyfish_habitat"


def run(root, route, ok=True):
    result = subprocess.run([str(exe), "--preview-root", str(root), "--tour", route],
                            capture_output=True, text=True, timeout=30)
    print(route, "exit", result.returncode, result.stdout.strip(), result.stderr.strip(), flush=True)
    assert (result.returncode == 0) == ok, f"tour {route}: exit {result.returncode}"
    return [line.split() for line in result.stdout.splitlines() if line.startswith(("enter ", "leave "))]


with TemporaryDirectory(dir=base) as directory:
    root = Path(directory)
    def state(zone):
        return root / "preview" / "marine_m2" / zone / "session.m2"

    first = run(root, f"{reef}:37,{ocean}:11,{reef}:5")
    assert [(r[0], r[1], int(r[2])) for r in first] == [
        ("enter", reef, 0), ("leave", reef, 37), ("enter", ocean, 0), ("leave", ocean, 11),
        ("enter", reef, 37), ("leave", reef, 42)]
    assert first[1][1:] == first[4][1:] and first[0][3:] != first[1][3:]
    before = state(ocean).read_bytes()
    again = run(root, f"{reef}:0")
    assert again[0][1:] == first[-1][1:] and state(ocean).read_bytes() == before
    other = run(root, f"{ocean}:0,{bed}:9,{moon}:80,{bed}:1,{moon}:0")
    assert other[0][1:] == first[3][1:] and other[3][1:] == other[6][1:]
    assert other[5][1:] == other[8][1:] and other[4][4] == other[5][4] == "3"
    assert other[4][5:] != other[5][5:]  # Actual ecosystem positions / animation phases.
    restored = run(root, f"{bed}:0,{moon}:0")
    assert restored[0][1:] == other[7][1:] and restored[2][1:] == other[5][1:]
    assert all(state(zone).is_file() for zone in (reef, ocean, bed, moon))
    assert all(row[4] == "0" for row in first)
    assert not list(root.rglob("marine.cfs")) and not list(root.rglob("freshwater.cfs"))
    run(root, "../reef_tropical:1", ok=False)
    # An intact foreign area's file must be refused and preserved byte-for-byte.
    state(reef).write_bytes(before)
    run(root, f"{reef}:1", ok=False)
    assert state(reef).read_bytes() == before
    state(reef).write_bytes(b"incomplete checkpoint")
    run(root, f"{reef}:1", ok=False)
    assert state(reef).read_bytes() == b"incomplete checkpoint"
    print("PASS: four independent sessions, return and restart continuity, default isolation, wrong-area and damaged files")
