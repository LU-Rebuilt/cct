"""Synthetic fixtures only. No installed game or network required."""
import json
from pathlib import Path
import subprocess
import sys
from tempfile import TemporaryDirectory
from zipfile import ZipFile, ZIP_DEFLATED


def run(*args, fail=False):
    proc = subprocess.run([sys.argv[1], *args], capture_output=True, text=True)
    if bool(proc.returncode) != fail:
        raise RuntimeError((args, proc.stderr, proc.stdout))
    return proc.stderr if fail else json.loads(proc.stdout)


def archive(path, name, data):
    with ZipFile(path, "w", ZIP_DEFLATED) as z:
        z.writestr(name, data)


def model(count, design=1, matrix="0,1,0,-1,0,0,0,0,1,3,4,5"):
    parts = "".join(
        f'<Brick refID="{i}" designID="{design}"><Part refID="{i}" designID="{design}" materials="1">'
        f'<Bone refID="{i}" transformation="{matrix}"/></Part></Brick>' for i in range(count))
    return '<LXFML versionMajor="5" versionMinor="0"><Bricks>' + parts + '</Bricks></LXFML>'


with TemporaryDirectory() as temp:
    base = Path(temp)
    res = base / "res"
    res.mkdir()
    definition = """<LEGOPrimitive><Collision>
      <Box sX="1" sY="2" sZ="3" tx="4" angle="45" az="1"/>
      <Sphere radius=".25" ty="2"/></Collision>
      <Connectivity><Axel type="7"/></Connectivity></LEGOPrimitive>"""
    archive(res / "brickdb.zip", "Primitives/1.xml", definition)
    source = base / "two.parts.lxf"
    archive(source, "IMAGE100.LXFML", model(129))
    report = base / "stats.json"
    stats = run("build", source, "--client", base, "--report", report)
    assert stats == json.loads(report.read_text())
    assert stats["bodies"] == 2 and stats["parts"] == 129
    target = source.with_suffix(".hkx")
    data = target.read_bytes()
    subprocess.run([sys.argv[2], target], check=True)
    info = run("inspect", target)
    assert info["boxes"] == info["spheres"] == 129
    assert info["otherShapes"] == info["moppTrees"] == 0
    assert "exists" in run("build", source, "--client", res, fail=True)
    plain = base / "plain.lxfml"
    plain.write_text(model(129))
    run("build", plain, "--client", res, "--output", target, "--replace")
    assert data == target.read_bytes()
    for invalid in (model(1, 999), model(1, matrix="2,0,0,0,1,0,0,0,1,0,0,0"), "<LXFML/>"):
        plain.write_text(invalid)
        run("build", plain, "--client", res, "--output", target, "--replace", fail=True)
        assert data == target.read_bytes()
    run("inspect", plain, fail=True)
