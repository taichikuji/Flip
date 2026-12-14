"""Replace only the kernel on the published ex5 image."""
from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "dev11-ex4"))
from package import package

if __name__ == "__main__":
    package(*(Path(arg).resolve() for arg in sys.argv[1:]),
            base_hash="2b00ab860f75427ec892121747b7403740b2c05f3708ab9b4aafe2d26c5276cf",
            base_image="Flip-v90-dev11-ex5.img", image_name="Flip-v90-dev11-ex6.img",
            member="zImage")
