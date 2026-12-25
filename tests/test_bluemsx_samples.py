"""Exercise the optional raw-sample loader with original synthetic test bytes."""
from pathlib import Path
import subprocess
import sys
import tempfile

source = Path(sys.argv[1]).resolve()
for path in ("system", "Src/Memory/PlayballSamples.h", "Src/Memory/NettouYakyuuSamples.h", "Src/SoundChips/VLM5030VoiceData.h"):
    assert not (source / path).exists(), path
with tempfile.TemporaryDirectory() as work:
    work = Path(work)
    (work / 'playball').mkdir()
    (work / 'playball/0.raw').write_bytes(bytes([128, 128, 128]))
    with (work / 'playball/2.raw').open('wb') as f:
        f.truncate(1024 * 1024 + 1)
    (work / 'playball/3.raw').touch()
    (work / 'test.c').write_text(r'''
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
typedef uint8_t UInt8;
typedef uint32_t UInt32;
#include "FlipExternalSamples.h"
char flip_sample_dir[PATH_MAX];
int main(int argc, char **argv) {
    assert(argc == 2);
    strcpy(flip_sample_dir, argv[1]);
    UInt32 len = 42;
    UInt8 *p = flipLoadSample("playball", 0, &len);
    assert(p && len == 3 && p[0] == 128 && p[2] == 128);
    free(p);
    for (unsigned i = 1; i < 4; i++) {
        len = 42;
        assert(!flipLoadSample("playball", i, &len) && !len);
    }
}
''')
    subprocess.run(['cc', '-Wall', '-Wextra', '-Werror', '-I', source / 'Src/Memory', work / 'test.c', '-o', work / 'test'], check=True)
    subprocess.run([work / 'test', work], check=True)
print('PASS: blueMSX external sample present, missing, oversized and empty')
