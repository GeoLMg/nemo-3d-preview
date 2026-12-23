"""Run in an isolated XDG cache after package installation."""
import tempfile
from pathlib import Path
import gi
gi.require_version("CinnamonDesktop", "3.0")
from gi.repository import CinnamonDesktop as C, Gio
from test import fixtures

factory = C.DesktopThumbnailFactory.new(C.DesktopThumbnailSize.NORMAL)
with tempfile.TemporaryDirectory() as tmp:
    for p in fixtures(Path(tmp)):
        file = Gio.File.new_for_path(str(p))
        mime = file.query_info("standard::content-type", 0, None).get_content_type()
        uri, mtime = file.get_uri(), int(p.stat().st_mtime)
        print(p.name, mime, flush=True)
        assert mime == "model/" + p.suffix[1:].lower()
        assert factory.can_thumbnail(uri, mime, mtime)
        pix = factory.generate_thumbnail(uri, mime)
        assert pix and pix.get_width() == pix.get_height() == 128
        alpha = pix.get_pixels()[3::4]
        assert min(alpha) == 0 and max(alpha) == 255 and any(0 < a < 255 for a in alpha)
        factory.save_thumbnail(pix, uri, mtime)
        assert factory.lookup(uri, mtime) and not factory.lookup(uri, mtime + 1)
print("PASS: MIME, Cinnamon thumbnailer, RGBA, cache and mtime")
