"""Replace only the kernel on the published ex4 image."""
from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "dev11-ex4"))
from package import package

if __name__ == "__main__":
    package(*(Path(arg).resolve() for arg in sys.argv[1:]),
            base_hash="440ba5370738e348df4ae7e7c6e9b7dfe0c444621a20e6d48f343cf1ea5db8da",
            base_image="Flip-v90-dev11-ex4.img", image_name="Flip-v90-dev11-ex5.img",
            member="zImage")
