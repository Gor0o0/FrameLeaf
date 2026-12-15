from pathlib import Path
import subprocess
import tempfile
import zipfile

here = Path(__file__).resolve().parent
with tempfile.TemporaryDirectory() as d:
    exe = Path(d) / "ziptest"
    archive = Path(d) / "Frames.zip"
    subprocess.run(["c++", "-std=c++17", "-Wall", "-Wextra", "-pedantic", str(here / "ziptest.cpp"), "-o", str(exe)], check=True)
    subprocess.run([str(exe), str(archive)], check=True)
    with zipfile.ZipFile(archive) as z:
        expected = {"Первая минута/001.png": b"\x89PNG\x00\xff", "Мои кадры/016.png": b"123456789"}
        assert z.namelist() == list(expected)
        assert all(info.flag_bits & 0x800 and info.compress_type == zipfile.ZIP_STORED for info in z.infolist())
        assert z.testzip() is None
        assert {name: z.read(name) for name in z.namelist()} == expected
print("ZIP UTF-8 paths, entry data, CRC-32 and store headers verified")
