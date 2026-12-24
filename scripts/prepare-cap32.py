"""Externalize firmware, CP/M snapshots and locale ROM patches."""
import hashlib
from pathlib import Path
import re
import sys

pattern = re.compile(r'((?:static |const )?(?:unsigned char|uint8_t|char))\s+(\w+)\s*((?:\[[^\]]*\])+)\s*=\s*\{(.*?)\};', re.S)

def payload(array):
    code = re.sub(r'/\*.*?\*/|//[^\n]*', '', array, flags=re.S)
    return bytes(int(x, 0) for x in re.findall(r'0x[0-9a-fA-F]+|\b[0-9]+\b', code))

def prepare(root):
    files = []
    for path in sorted((root / 'cap32/rom').glob('*.h')):
        def external(match):
            kind, name, dim, array = match.groups()
            data = payload(array)
            if not data:
                raise ValueError(f'empty ROM {name}')
            files.append((name, len(data), hashlib.md5(data).digest()))
            kind = kind.removeprefix('const ')
            return f'{kind} {name}{dim if dim != "[]" else f"[{len(data)}]"};'
        original = path.read_text()
        updated, count = pattern.subn(external, original)
        if not count:
            raise ValueError(f'no firmware in {path.name}')
        path.write_text(updated)
    if len(files) != 8:
        raise ValueError(f'expected eight exact firmware parts, found {len(files)}')
    # CP/M arrays are used from slots.c, so declare them there and define them
    # in cap32.c alongside the other external buffers.
    path = root / 'cap32/rom/cpm.h'
    code = path.read_text()
    path.write_text(code.replace('const uint32_t CPM_SIZE = (128*1024) + sizeof(t_SNA_header);', ''))
    path = root / 'cap32/slots.c'
    code = path.read_text()
    marker = '#include "rom/cpm.h"'
    assert code.count(marker) == 1
    path.write_text(code.replace(marker, '''const uint32_t CPM_SIZE = (128*1024) + sizeof(t_SNA_header);
extern uint8_t CPM[];
extern uint8_t CPM_SYS[];'''))
    rows = '\n'.join('  {' + f'"{name}.bin", (unsigned char *){name}, sizeof({name}), '
                     + '{' + ', '.join(f'0x{x:02x}' for x in digest) + '}},'
                     for name, _, digest in files)
    loader = '''
#include "rom/cpm.h"
#include "utils/md5.h"

bool load_cap32_firmware(const char *directory)
{
  static const struct {
    const char *name;
    unsigned char *data;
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
    int length = snprintf(path, sizeof(path), "%s/cap32/%s", directory, files[i].name);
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
    path = root / 'cap32/cap32.c'
    code = path.read_text()
    marker = '#include "rom/amsdos.h"'
    assert code.count(marker) == 1
    path.write_text(code.replace(marker, marker + '\n' + loader))
    path = root / 'libretro/libretro-core.c'
    code = path.read_text()
    marker = 'void retro_init(void)\n{'
    assert code.count(marker) == 1
    code = code.replace(marker, 'bool load_cap32_firmware(const char *directory);\nstatic bool firmware_ready;\n\n' + marker)
    marker = '   // TODO: future use to load custom bios'
    assert code.count(marker) == 1
    code = code.replace(marker, '''   firmware_ready = load_cap32_firmware(retro_system_bios_directory);
   if (!firmware_ready)
   {
      LOGI("Missing or incorrect firmware in system/cap32.\\n");
      return;
   }

''' + marker)
    marker = 'void retro_deinit(void)\n{'
    assert code.count(marker) == 1
    code = code.replace(marker, marker + '''
   if (!firmware_ready)
   {
      if(dc)
         dc_free(dc);
      dc = NULL;
      return;
   }
''')
    marker = 'bool retro_load_game(const struct retro_game_info *game)\n{'
    assert code.count(marker) == 1
    path.write_text(code.replace(marker, marker + '\n   if (!firmware_ready)\n      return false;'))
    path = root / 'Makefile.common'
    code = path.read_text()
    path.write_text(code + '\nSOURCES_C += $(LIBRETRO_COMM_DIR)/utils/md5.c\n')
    path = root / 'Makefile'
    code = path.read_text()
    path.write_text(code.replace(' -march=armv5te -mtune=arm926ej-s', '').replace('-Wl,-no-undefined', '-Wl,--no-undefined'))
    for name, size, _ in files:
        print(f'{name}.bin {size}')

if __name__ == '__main__':
    prepare(Path(sys.argv[1]))
