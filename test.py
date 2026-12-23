import os
import struct
import subprocess
import tempfile
import zipfile
from pathlib import Path

exe = os.getenv("THUMBNAILER", "./nemo-3d-thumbnailer")
points = [(0, 0, 0), (1, 0, 0), (0, 1, 0), (0, 0, 1)]
faces = [(0, 2, 1), (0, 1, 3), (0, 3, 2), (1, 2, 3)]
obj = "".join("v %s %s %s\n" % p for p in points) + "".join(
    "f %d//1 %d//1 %d//1\n" % tuple(i - 4 for i in t) for t in faces)
ascii_stl = "solid tetra\n"
binary = struct.pack("<80sI", b"solid tetra", len(faces))
for t in faces:
    ascii_stl += "facet normal 0 0 0\nouter loop\n"
    ascii_stl += "".join("vertex %d %d %d\n" % points[i] for i in t)
    ascii_stl += "endloop\nendfacet\n"
    binary += struct.pack("<12fH", 0, 0, 0, *(x for i in t for x in points[i]), 0)
ascii_stl += "endsolid tetra\n"
mesh = '<object id="1"><mesh><vertices>' + "".join(
    '<vertex x="%s" y="%s" z="%s"/>' % p for p in points)
mesh += '</vertices><triangles>' + "".join(
    '<triangle v1="%s" v2="%s" v3="%s"/>' % t for t in faces)
mesh += '</triangles></mesh></object>'


def model(resources, build=''):
    return ('<model xmlns="http://schemas.microsoft.com/3dmanufacturing/core/2015/02" '
            'xmlns:p="http://schemas.microsoft.com/3dmanufacturing/production/2015/06">'
            f'<resources>{resources}</resources><build>{build}</build></model>')


def fixtures(d):
    (d / "Модель 1.obj").write_text(obj)
    (d / "plain.stl").write_text(ascii_stl)
    (d / "binary.STL").write_bytes(binary)
    with zipfile.ZipFile(d / "tetra.3mf", "w", zipfile.ZIP_DEFLATED) as z:
        z.writestr("3D/3dmodel.model", model(mesh, '<item objectid="1"/>'))
    with zipfile.ZipFile(d / "parts.3mf", "w", zipfile.ZIP_DEFLATED) as z:
        z.writestr("_rels/.rels", '<Relationships><Relationship Type="http://schemas.microsoft.com/3dmanufacturing/2013/01/3dmodel" Target="/3D/main.model"/></Relationships>')
        z.writestr("3D/main.model", model(
            '<object id="2"><components><component p:path="/3D/parts/a.model" objectid="1" transform="1 0 0 0 1 0 0 0 1 5 0 0"/></components></object>',
            '<item objectid="2"/>'))
        z.writestr("3D/parts/a.model", model(mesh))
    return sorted(d.iterdir())


def run(src, size=128, valid=True):
    out = src.with_suffix(".png")
    out.unlink(missing_ok=True)
    proc = subprocess.run([exe, str(size), src, out], capture_output=True, timeout=22)
    if not valid:
        assert proc.returncode == 1 and not out.exists(), (src, proc)
        return
    assert proc.returncode == 0, proc
    data = out.read_bytes()
    assert data.startswith(b"\x89PNG\r\n\x1a\n")
    assert struct.unpack_from(">II", data, 16) == (size, size)
    return data


if __name__ == "__main__":
    with tempfile.TemporaryDirectory() as tmp:
        d = Path(tmp)
        samples = fixtures(d)
        assert len({run(p) for p in samples}) == 1
        for size in (64, 256, 512, 1024):
            run(samples[0], size)
        run(samples[0], 1025, False)
        for name, content in [('a.obj', b''), ('b.obj', b'v 0 0 0\nf 1 2 3'),
                              ('a.stl', binary[:-1]), ('b.stl', b'solid x\nfacet'),
                              ('a.3mf', b'PK junk'), ('c.obj', b'v nan 0 0\nf 1 1 1')]:
            (d / name).write_bytes(content)
            run(d / name, valid=False)
        for xml in ['<model>', '<!DOCTYPE model><model/>', model(
                '<object id="1"><components><component objectid="1"/></components></object>',
                '<item objectid="1"/>')]:
            with zipfile.ZipFile(d / 'bad.3mf', 'w') as z:
                z.writestr('3D/3dmodel.model', xml)
            run(d / 'bad.3mf', valid=False)
        print("PASS: 5 equivalent models, 5 sizes, invalid size, 9 damaged inputs")
        cover = run(samples[0], 64)
        for data in (cover, b'broken'):
            path = d / "cover.3MF"
            with zipfile.ZipFile(path, "w") as z:
                z.writestr("_rels/.rels", '<Relationships><Relationship Type="http://schemas.openxmlformats.org/package/2006/relationships/metadata/thumbnail" Target="/custom.png"/></Relationships>')
                z.writestr("custom.png", data)
                z.writestr("3D/3dmodel.model", model(mesh, '<item objectid="1"/>' if data != cover else ''))
            assert run(path, 64) == cover
        print("PASS: embedded 3MF PNG and fallback after corrupt PNG")
