#!/usr/bin/env python3
"""Which steps of the shader tour are worth running (tools/quest_shader_tour.py).

The same file in both repositories.

A step is one thing the tour does: a room's visit, the kills there, a cutscene, a world's beams,
a boss fight.
After each, the console's `pipeuse take` gives the hashes of the pipelines the game's draws looked
up during it (aurora_pipeline_use_tap). From those sets the tour keeps a cover: the steps that
together draw with every pipeline any step drew with, picked greedily by new pipelines per second
of tour. tools/shader_tour_yield.tsv records it, one line a step:

    step <tab> new <tab> used <tab> seconds <tab> detail

`new` is what the step adds to the cover (0: every pipeline it draws with, a cheaper step draws
with too), `used` all it drew with. A tour runs the steps whose `new` is above 0 and the steps the
record does not list (rooms and cutscenes added since); `--all` runs and measures every step again.
The record belongs to one layout of the list (the `# list` line): pipeline hashes of another layout
are other numbers, so after a layout change every step runs.

The hash sets themselves stay in the tour's output folder (uses.jsonl, not committed): a later
tour's cover is computed over every step measured there.

    python tools/shader_tour_steps.py cover build/quest-tour      # the record again, from uses.jsonl
    python tools/shader_tour_steps.py show                        # the record's totals
"""

import argparse
import heapq
import json
import re
import sys
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
RECORD = ROOT / "tools" / "shader_tour_yield.tsv"
HASH_LINE = re.compile(r"^[0-9a-f]{16}( [0-9a-f]{16})*$")
# A step that failed this many times in one output folder is left alone (a start that hangs the
# game would otherwise be tried at every --resume).
MAX_FAILURES = 2


def layout_id(root=ROOT):
    """The list's layout: pipeline hashes compare only between builds that agree on it."""
    def constant(path, name):
        m = re.search(rf"constexpr\s+\w+\s+{name}\s*=\s*(\d+)\s*;", (root / path).read_text(encoding="utf-8"))
        if not m:
            raise SystemExit(f"{name} not found in {path}")
        return m.group(1)
    return ".".join([constant("extern/aurora/lib/gx/pipeline.hpp", "GXPipelineConfigVersion"),
                     constant("extern/aurora/lib/gfx/pipeline_cache.cpp", "PortGxLayoutEpoch"),
                     constant("extern/aurora/lib/gfx/pipeline_cache.cpp", "PipelineCacheSchema")])


def read_record(path=RECORD):
    """(layout, {step: {"new", "used", "seconds", "detail"}}) of a record file; ("", {}) without."""
    layout, rows = "", {}
    if not Path(path).is_file():
        return layout, rows
    for line in Path(path).read_text(encoding="utf-8").splitlines():
        if line.startswith("# list "):
            layout = line[len("# list "):].strip()
        if not line or line.startswith("#") or line.startswith("step\t"):
            continue
        cells = line.split("\t")
        if len(cells) < 4:
            continue
        rows[cells[0]] = {"new": int(cells[1]), "used": int(cells[2]), "seconds": float(cells[3]),
                          "detail": cells[4] if len(cells) > 4 else ""}
    return layout, rows


def write_record(rows, layout, path=RECORD):
    lines = ["# PrimedGun shader tour: the pipelines each step draws with that no cheaper step does.",
             "# Written by tools/quest_shader_tour.py (see tools/shader_tour_steps.py). A tour runs the",
             "# steps whose `new` is above 0 and the steps this file does not list; --all runs them all.",
             f"# list {layout}",
             "step\tnew\tused\tseconds\tdetail"]
    for step, row in rows.items():
        lines.append(f"{step}\t{row['new']}\t{row['used']}\t{row['seconds']:.0f}\t{row.get('detail', '')}")
    Path(path).write_text("\n".join(lines) + "\n", encoding="utf-8", newline="\n")


def read_uses(path, layout):
    """{step: {"hashes": set, "seconds", "detail"}} of a uses.jsonl, the last measure of each step,
    in the order the steps were first measured. Other layouts' lines are left out."""
    uses = {}
    if not Path(path).is_file():
        return uses
    with open(path, encoding="utf-8") as f:
        for line in f:
            try:
                entry = json.loads(line)
            except ValueError:
                continue  # a line cut short by a stop
            if entry.get("layout") != layout:
                continue
            uses[entry["step"]] = {"hashes": set(entry["hashes"]), "seconds": entry["seconds"],
                                   "detail": entry.get("detail", "")}
    return uses


def always(step):
    """Steps a tour cannot leave out: a world's start comes with its first step."""
    return step.startswith("boot:")


def cover(uses):
    """{step: new}: the steps a tour cannot leave out first, then the best new pipelines per
    second until nothing is left to add."""
    covered, new = set(), {step: 0 for step in uses}
    for step, use in uses.items():
        if always(step):
            new[step] = len(use["hashes"] - covered)
            covered |= use["hashes"]

    def score(step):
        return -len(uses[step]["hashes"] - covered) / max(uses[step]["seconds"], 1.0)

    heap = [(score(step), i, step) for i, step in enumerate(uses) if not always(step)]
    heapq.heapify(heap)
    while heap:
        _old, i, step = heapq.heappop(heap)
        now = score(step)
        if now == 0:
            continue
        # A score only falls as the cover grows: the top entry is the best once it is current.
        if heap and now > heap[0][0]:
            heapq.heappush(heap, (now, i, step))
            continue
        new[step] = len(uses[step]["hashes"] - covered)
        covered |= uses[step]["hashes"]
    return new


def record_from(uses, old_rows):
    """The record's rows: the measured steps with their place in the cover, and the old rows of the
    steps not measured in this layout (a tour that ran only the cover leaves the others as they were)."""
    new = cover(uses)
    rows = {}
    for step, use in uses.items():
        rows[step] = {"new": new[step], "used": len(use["hashes"]), "seconds": use["seconds"],
                      "detail": use["detail"]}
    for step, row in old_rows.items():
        rows.setdefault(step, row)
    return rows


def summary(rows):
    kept = [r for r in rows.values() if r["new"] > 0]
    return (f"{len(kept)} of {len(rows)} steps add pipelines: {sum(r['seconds'] for r in kept) / 60:.0f} min "
            f"of {sum(r['seconds'] for r in rows.values()) / 60:.0f} min")


class Steps:
    """A tour's steps: which to run, their measures, and the record at the end."""

    def __init__(self, out, full, say, root=ROOT):
        self.out = Path(out)
        self.say = say
        self.record_path = root / "tools" / "shader_tour_yield.tsv"
        self.layout = layout_id(root)
        recorded, self.rows = read_record(self.record_path)
        if self.rows and recorded != self.layout:
            say(f"the record is of list layout {recorded}, this build's is {self.layout}: every step runs")
            self.rows = {}
        self.full = full or not self.rows
        self.done_path = self.out / "done.txt"
        self.failed_path = self.out / "failed.txt"
        self.uses_path = self.out / "uses.jsonl"
        self.done = set(self.done_path.read_text().split("\n")) if self.done_path.exists() else set()
        failed = self.failed_path.read_text().split("\n") if self.failed_path.exists() else []
        self.failures = {step: failed.count(step) for step in set(failed) if step}
        self.started = time.monotonic()
        self.drawn = set()  # what the running step has drawn with so far (poll)

    def wanted(self, step):
        if step in self.done or self.failures.get(step, 0) >= MAX_FAILURES:
            return False
        if self.full:
            return True
        row = self.rows.get(step)
        return row is None or row["new"] > 0

    def detail(self, step):
        """What the record says the step did (the enemy kinds a kills step killed)."""
        return self.rows.get(step, {}).get("detail", "")

    def begin(self):
        self.started = time.monotonic()
        self.drawn = set()

    def poll(self, console, timeout=120):
        """Adds what was drawn with since the last take to the running step's measure; returns how
        many of those pipelines the step had not drawn with yet. A cutscene that still plays but
        draws nothing new has shown what it will show."""
        hashes = self.take(console, timeout)
        new = len(hashes - self.drawn)
        self.drawn |= hashes
        return new

    def take(self, console, timeout=120):
        """The hashes of the pipelines drawn with since the last take."""
        ok, text = console.run("pipeuse take", timeout=timeout)
        if not ok:
            raise RuntimeError(f"pipeuse take: {text.splitlines()[-1]}")
        hashes = set()
        for line in text.splitlines():
            if HASH_LINE.match(line):
                hashes.update(line.split())
        return hashes

    def end(self, console, step, detail="", done=True):
        """Measures the step that began at begin(): what it drew with, and how long it took.
        Without a console (one the step left unable to answer), what poll() took is the measure."""
        hashes = (self.take(console) if console is not None else set()) | self.drawn
        self.drawn = set()
        seconds = round(time.monotonic() - self.started, 1)
        with open(self.uses_path, "a", encoding="utf-8") as f:
            f.write(json.dumps({"layout": self.layout, "step": step, "seconds": seconds, "detail": detail,
                                "hashes": sorted(hashes)}) + "\n")
        if done:
            self.done.add(step)
            with open(self.done_path, "a", encoding="utf-8") as f:
                f.write(step + "\n")
        return len(hashes)

    def fail(self, step):
        self.drawn = set()
        self.failures[step] = self.failures.get(step, 0) + 1
        with open(self.failed_path, "a", encoding="utf-8") as f:
            f.write(step + "\n")

    def finish(self, planned=None):
        """Writes the record from every step measured in this output folder. `planned(step)`, when
        given, says whether the tour still plans a step: the measures and rows of the others (a
        room the tour no longer kills in) are left out, so they take no credit in the cover."""
        uses = read_uses(self.uses_path, self.layout)
        rows = self.rows
        if planned is not None:
            uses = {step: use for step, use in uses.items() if always(step) or planned(step)}
            rows = {step: row for step, row in rows.items() if always(step) or planned(step)}
        if not uses:
            return
        rows = record_from(uses, rows)
        write_record(rows, self.layout, self.record_path)
        self.say(f"{self.record_path.name}: {summary(rows)}")


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = p.add_subparsers(dest="command", required=True)
    c = sub.add_parser("cover", help="write the record again from a tour's uses.jsonl")
    c.add_argument("out", help="the tour's output folder")
    sub.add_parser("show", help="the record's totals")
    args = p.parse_args()
    layout = layout_id()
    recorded, rows = read_record()
    if args.command == "cover":
        uses = read_uses(Path(args.out) / "uses.jsonl", layout)
        if not uses:
            sys.exit(f"no step of list layout {layout} in {args.out}/uses.jsonl")
        rows = record_from(uses, rows if recorded == layout else {})
        write_record(rows, layout)
    elif not rows:
        sys.exit(f"no record ({RECORD})")
    print(f"list layout {layout if args.command == 'cover' else recorded}: {summary(rows)}")
    kinds = {}
    for step, row in rows.items():
        kind = kinds.setdefault(step.split(":", 1)[0], [0, 0, 0])
        kind[0] += 1
        kind[1] += row["new"] > 0
        kind[2] += row["new"]
    for name, (count, kept, new) in kinds.items():
        print(f"  {name:8} {kept:4} of {count:4} steps, {new:5} pipelines")
    return 0


if __name__ == "__main__":
    sys.exit(main())
