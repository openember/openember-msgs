"""Exercise C++/Nanopb interoperability and bounded decoder rejection."""
from pathlib import Path
import subprocess
import sys
import tempfile


def main():
    nanopb, source = (Path(arg).resolve() for arg in sys.argv[1:3])
    compiler, cpp_test = sys.argv[3:5]
    protos = ["openember/msgs/common/v1/common", "openember/msgs/geometry/v1/geometry",
              "openember/msgs/navigation/v1/odometry"]
    with tempfile.TemporaryDirectory(prefix="openember-odometry-nanopb-") as directory:
        output = Path(directory)
        subprocess.run([sys.executable, str(nanopb / "generator/nanopb_generator.py"),
                        "-I", str(source / "proto"), "-f", str(source / "nanopb/openember_msgs.options"),
                        "-D", str(output), *[str(source / "proto" / (proto + ".proto")) for proto in protos]],
                       check=True, timeout=15)
        executable = output / "odometry_nanopb_test"
        subprocess.run([compiler, "-std=c11", "-Wall", "-Wextra", "-Werror", "-I", str(nanopb), "-I", str(output),
                        str(source / "tests/odometry_nanopb_test.c"),
                        *[str(output / (proto + ".pb.c")) for proto in protos],
                        *[str(nanopb / unit) for unit in ("pb_common.c", "pb_encode.c", "pb_decode.c")],
                        "-o", str(executable)], check=True, timeout=10)
        subprocess.run([cpp_test, "--write-fixtures", directory], check=True, timeout=2)
        subprocess.run([str(executable), directory], check=True, timeout=2)
        subprocess.run([cpp_test, "--check-nanopb", str(output / "nanopb.bin")], check=True, timeout=2)


if __name__ == "__main__":
    main()
