"""Check the SDR bases and thumbnails of the ISO/IEC 18477-4 streams.

Run with a local copy of ISO_IEC_18477-4_Ed-1.zip and the p61_layers_probe
executable. The archive stays outside the repository. This does not check
the HDR enhancement or conformance of reconstructed HDR samples.
"""
from hashlib import sha256
from io import BytesIO
from pathlib import Path
from subprocess import check_output
from sys import argv
from tempfile import TemporaryDirectory
from zipfile import ZipFile


def check(archive, probe):
    data = Path(archive).read_bytes()
    assert sha256(data).hexdigest() == "46c4672f1c3339f61fc88c111193abb605884a1509dbdaee2a9694fcbe324b75"
    with ZipFile(BytesIO(data)) as package:
        streams = package.read("streams.zip")
    with TemporaryDirectory() as temp, ZipFile(BytesIO(streams)) as inputs:
        sample = Path(temp) / "base.jpg"
        names = [n for n in inputs.namelist() if n.endswith(".jpg")]
        assert len(names) == 63
        for name in names:
            sample.write_bytes(inputs.read(name))
            result = check_output([probe], input=str(sample) + "\n", text=True)
            assert result.strip().endswith(" PASS") and " FAIL " not in result, (name, result)
    print("63 JPEG XT SDR bases and thumbnails passed")


if __name__ == "__main__":
    check(*argv[1:])
