"""Preserve original emulator patches, but load exact user-owned ROMs externally."""
import hashlib
from pathlib import Path
import re
import sys

pattern = re.compile(r'char (\w+_rom)\[\]\s*=\s*\{(.*?)\};', re.S)

def prepare(root):
    files = []
    for path in sorted((root / 'src/rom').glob('*.inc')):
        def external(match):
            name, code = match.groups()
            values = bytes(int(x, 16) for x in re.findall(r'0x[0-9a-fA-F]{2}\b', code))
            if not values:
                raise ValueError(f'empty ROM {name}')
            files.append((name, len(values), hashlib.md5(values).digest()))
            return f'char {name}[{len(values)}];'
        original = path.read_text()
        updated, count = pattern.subn(external, original)
        if not count:
            raise ValueError(f'no ROM in {path.name}')
        path.write_text(updated)
    if len(files) != 18:
        raise ValueError(f'expected 18 exact ROMs, found {len(files)}')
    # The original patch offsets depend on the exact ROM revision.
    rows = '\n'.join('  {' + f'"{name}.bin", {name}, sizeof({name}), '
                     + '{' + ', '.join(f'0x{x:02x}' for x in digest) + '}},'
                     for name, _, digest in files)
    loader = '''
#include <stdio.h>
#include "md5.h"

bool LoadExternalRoms(const char *directory)
{
  static const struct {
    const char *name;
    char *data;
    size_t size;
    unsigned char digest[16];
  } files[] = {
''' + rows + '''
  };
  if (!directory || !*directory)
    return false;
  for (size_t i = 0; i < sizeof(files) / sizeof(files[0]); ++i)
  {
    char path[4096];
    int length = snprintf(path, sizeof(path), "%s/theodore/%s", directory, files[i].name);
    if (length < 0 || (size_t)length >= sizeof(path))
      return false;
    FILE *f = fopen(path, "rb");
    if (!f)
      return false;
    bool ok = fread(files[i].data, 1, files[i].size, f) == files[i].size
              && fgetc(f) == EOF && !ferror(f);
    fclose(f);
    if (!ok)
      return false;
    unsigned char digest[16];
    MD5_CTX ctx;
    MD5_Init(&ctx);
    MD5_Update(&ctx, files[i].data, files[i].size);
    MD5_Final(digest, &ctx);
    if (memcmp(digest, files[i].digest, sizeof(digest)) != 0)
      return false;
  }
  return true;
}
'''
    path = root / 'src/motoemulator.c'
    source = path.read_text()
    marker = '#include "rom/basic-128_memo7.inc"'
    assert source.count(marker) == 1
    path.write_text(source.replace(marker, marker + '\n' + loader))
    path = root / 'src/libretro.c'
    source = path.read_text()
    marker = 'static pixel_fmt_t *video_buffer = NULL;'
    assert source.count(marker) == 1
    source = source.replace(marker, marker + '\nstatic bool firmware_ready;\nbool LoadExternalRoms(const char *directory);')
    marker = '  Hardreset();\n#ifdef _3DS'
    assert source.count(marker) == 1
    source = source.replace(marker, '''  const char *directory = NULL;
  firmware_ready = environ_cb(RETRO_ENVIRONMENT_GET_SYSTEM_DIRECTORY, &directory)
                   && LoadExternalRoms(directory);
  if (!firmware_ready)
  {
    LOG_ERROR("Missing or incorrect ROMs in system/theodore.\\n");
    return;
  }
  Hardreset();
#ifdef _3DS''')
    marker = 'bool retro_load_game(const struct retro_game_info *game)\n{'
    assert source.count(marker) == 1
    path.write_text(source.replace(marker, marker + '\n  if (!firmware_ready)\n    return false;'))
    path = root / 'Makefile'
    source = path.read_text()
    path.write_text(source.replace(' -march=armv5te -mtune=arm926ej-s', '').replace('-Wl,-no-undefined', '-Wl,--no-undefined'))
    for name, size, _ in files:
        print(f'{name}.bin {size}')

if __name__ == '__main__':
    prepare(Path(sys.argv[1]))
