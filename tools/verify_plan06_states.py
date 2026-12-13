"""Independent expectations for snapshots from the two real preview controllers."""
import csv
import math
import sys
from pathlib import Path

# Canonical 60-second stage anchors: ambient, water RGB and background flow XY.
LIGHT = ("ambient", "r", "g", "b", "drift_x", "drift_y")
ANCHORS = (
    (.82, 1, .88, .74, .038, -.012),
    (1, 1, 1, 1, 0, 0),
    (.76, 1, .78, .66, -.05, .014),
    (.57, .60, .91, 1.09, -.017, -.015),
)
CYCLE_TICKS = (0, 1800, 3599, 3601, 5400, 7199, 7201, 9000, 10799, 10801, 12600, 14399, 14401)
# case, tick since last world reset, phase, accepted food, paused.
ACTIONS = [
    ("reset",0,.25,0,0), ("replay-a",6,.25+6/14400,0,0),
    ("replay-b",6,.25+6/14400,0,0), ("paused",6,.25+6/14400,0,1),
    ("lock-dawn",6,0,0,1), ("lock-day",6,.25,0,1),
    ("lock-dusk",6,.5,0,1), ("lock-night",6,.75,0,1),
    ("feed-twice",6,.75,4,1), ("disturb",6,.75,4,1),
    ("resume",9,.75+3/14400,4,0), ("quality",9,.75+3/14400,4,0),
    ("effects-off",9,.75+3/14400,4,0), ("effects-on",9,.75+3/14400,4,0),
]
EXPECTED = ([("initial",0,.25,0,0)] +
            [("cycle",t,(t%14400)/14400,0,0) for t in CYCLE_TICKS] + ACTIONS)


def verify(path):
    with path.open(newline="") as src:
        rows = list(csv.DictReader(src))
    assert len(rows) == 2*len(EXPECTED), "Missing or extra snapshot"
    for profile in ("windows", "esp-preview"):
        group = [x for x in rows if x["profile"] == profile]
        assert len(group) == len(EXPECTED)
        for row, (name,tick,phase,food,paused) in zip(group,EXPECTED):
            context = (profile,name,tick)
            segment = phase * 4
            stage = int(segment)
            fraction = segment-stage
            weight = fraction**2 * (3-2*fraction)
            assert row["case"] == name and int(row["tick"]) == tick, context
            assert abs(float(row["seconds"])-tick/60) < 1e-8, context
            assert int(row["stage"]) == stage and abs(float(row["phase"])-phase) < 1e-8, context
            for field, left, right in zip(LIGHT, ANCHORS[stage], ANCHORS[(stage+1)%4]):
                assert abs(float(row[field])-(left+(right-left)*weight)) < 2e-6, (context,field)
            tier = int(name in ("quality","effects-off","effects-on"))
            quality = 0 if profile == "esp-preview" else (1 if tier else 2)
            assert int(row["quality"]) == quality and int(row["food"]) == food, context
            assert int(row["paused"]) == paused, context
            for switch in ("plants","caustics","bubbles","silt"):
                assert int(row[switch]) == int(name != "effects-off"), (context,switch)
            for component in ("flow_x","flow_y"):
                assert math.isfinite(float(row[component])) and abs(float(row[component])) <=220, context
        by_case = {row["case"]:row for row in group}
        for component in ("flow_x","flow_y"):
            assert by_case["replay-a"][component] == by_case["replay-b"][component]
            assert by_case["paused"][component] == by_case["replay-b"][component]
            assert float(by_case["disturb"][component]) < float(by_case["feed-twice"][component]) - 10
        assert float(by_case["replay-a"]["flow_x"]) > 0 and float(by_case["replay-a"]["flow_y"]) < 0
    print(f"PASS {len(EXPECTED)} prescribed states per profile, {len(rows)} snapshots including signed flow, phase, input and replay")


if __name__ == "__main__":
    verify(Path(sys.argv[1]))
