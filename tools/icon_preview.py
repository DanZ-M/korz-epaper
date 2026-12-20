#!/usr/bin/env python3
"""Shows the custom icons (config/widgets/*.inc, or _DATA in config/epd_icons_config.h) before you build.

  python3 tools/icon_preview.py config/epd_icons_config.h                 each custom icon as text
  python3 tools/icon_preview.py config/epd_icons_config.h --screen s.png  the whole 200x200 screen as a picture

Text: # is black, . is white, _ is see-through. The screen picture shows USB output, profile 1, battery 80%,
layer 1, volume 4, both halves connected and the caliper ready, with your icons and places in it.
The screen picture needs Pillow (pip install pillow). The checks are the same as the build's: the number of
bytes must be ((W+7)//8) * H.
"""
import os, re, sys

HERE = os.path.dirname(os.path.abspath(__file__))
SRC = os.path.join(HERE, '..', 'src')


def read_defines(path):
    text = open(path).read()
    text = re.sub(r'/\*.*?\*/', '', text, flags=re.S)
    text = re.sub(r'//[^\n]*', '', text)
    text = re.sub(r'\\\s*\n', ' ', text)
    d = {}
    for m in re.finditer(r'^[ \t]*#[ \t]*define[ \t]+(\w+)[ \t]+([^\n]*)$', text, re.M):
        d[m.group(1)] = m.group(2).strip()
    return d


def default_icons():
    """name -> (w, h, bytes after the palette, see_through) from src/epd_icons.c"""
    t = open(os.path.join(SRC, 'epd_icons.c')).read()
    maps = {}
    for m in re.finditer(r'static const LV_ATTRIBUTE_MEM_ALIGN uint8_t (\w+)_map\[\] = \{(.*?)\};', t, re.S):
        maps[m.group(1)] = [int(x, 16) for x in re.findall(r'0x[0-9a-fA-F]+', m.group(2))]
    out = {}
    for m in re.finditer(r'const lv_image_dsc_t (\w+) = \{(.*?)\};', t, re.S):
        n, b = m.group(1), m.group(2)
        w = int(re.search(r'header\.w = (\d+)', b).group(1))
        h = int(re.search(r'header\.h = (\d+)', b).group(1))
        pal = maps[n][:8]
        out[n[4:]] = (w, h, maps[n][8:], pal[7] == 0, 1)   # (w, h, bytes, see-through, black bit)
    return out


def pixels(w, h, data, black_bit):
    s = (w + 7) // 8
    return [[(data[y * s + x // 8] >> (7 - x % 8)) & 1 == black_bit for x in range(w)] for y in range(h)]


def inc_file(cfgdir, name):
    path = os.path.join(cfgdir, 'widgets', name.lower() + '.inc')
    if not os.path.isfile(path):
        return None
    t = open(path).read()
    t = re.sub(r'/\*.*?\*/', '', t, flags=re.S)
    return re.sub(r'//[^\n]*', '', t)


def custom_icons(cfg, cfgdir='.'):
    if cfg.get('EPD_ICONS_CUSTOM', '0') != '1':
        return {}, ['EPD_ICONS_CUSTOM is 0: every icon is the built-in one (set it to 1 to use yours)']
    icons, notes = {}, []
    names = set()
    for k, v in cfg.items():
        m = re.fullmatch(r'EPD_ICON_(\w+)_CUSTOM', k)
        if m and v == '1':
            names.add(m.group(1))
    wd = os.path.join(cfgdir, 'widgets')
    if os.path.isdir(wd):
        for f in sorted(os.listdir(wd)):
            if f.endswith('.inc') and cfg.get('EPD_ICON_%s_CUSTOM' % f[:-4].upper(), '1') != '0':
                names.add(f[:-4].upper())
    for U in sorted(names):
        dw, dh = default_icons()[U.lower()][:2]
        name = U.lower()
        W = int(cfg.get('EPD_ICON_%s_W' % U, dw))
        H = int(cfg.get('EPD_ICON_%s_H' % U, dh))
        raw = cfg.get('EPD_ICON_%s_DATA' % U)
        inc = inc_file(cfgdir, name)
        if inc is not None and raw is not None:
            notes.append('%s: the bytes are in widgets/%s.inc and in _DATA; keep only one' % (name, name)); continue
        if inc is not None:
            raw = inc
        inv = cfg.get('EPD_ICON_%s_INVERT' % U, '0') == '1'
        if raw is None:
            notes.append('%s: _CUSTOM is 1 but there are no bytes (widgets/%s.inc or _DATA)' % (name, name)); continue
        data = [int(x, 16) for x in re.findall(r'0x[0-9a-fA-F]+', raw)]
        need = (W + 7) // 8 * H
        if W < 1 or H < 1 or len(data) != need:
            notes.append('%s: %d bytes pasted, but %dx%d needs %d ((W+7)//8 * H). The build would stop here.'
                         % (name, len(data), W, H, need)); continue
        icons[name] = (W, H, data, name.startswith('arc_'), 1 if inv else 0)
    return icons, notes


DEFAULT_POS = {  # the same numbers as src/epd_layout.h
    'OUTPUT': (8, 8), 'PROFILE': (56, 14), 'BATTERY': (172, 8), 'SPHERE': (53, 68), 'ARC': (42, 48),
    'HALF_L': (6, 157), 'HALF_R': (146, 157), 'CAL': (78, 157), 'TEMP': (8, 48)}


def place(cfg, group):
    x, y = DEFAULT_POS[group]
    try:
        x = int(cfg.get('EPD_%s_X' % group, x)); y = int(cfg.get('EPD_%s_Y' % group, y))
    except ValueError:
        print('note: EPD_%s_X/Y is not a plain number, the built-in place is shown' % group)
    return x, y


def main():
    args = sys.argv[1:]
    if not args:
        print(__doc__); return 1
    cfg = read_defines(args[0])
    shot = args[args.index('--screen') + 1] if '--screen' in args else None
    icons, notes = custom_icons(cfg, os.path.dirname(os.path.abspath(args[0])))
    for n in notes:
        print('note:', n)
    for name, (w, h, data, see, bit) in icons.items():
        print('\n%s  %dx%d' % (name, w, h))
        for row in pixels(w, h, data, 1 if bit == 1 else 0):
            print(''.join('#' if p else '.' for p in row))
    if not shot:
        return 0
    from PIL import Image, ImageDraw
    dflt = default_icons()
    im = Image.new('RGB', (200, 200), 'white')

    def put(name, group):
        pick = icons.get(name) or dflt[name]
        w, h, data, see, bit = pick
        # built-in icons: a 1 bit is black; a custom one with INVERT 0 has white 1 bits
        px = pixels(w, h, data, 1 if bit == 1 else 0)
        x0, y0 = place(cfg, group)
        for y in range(h):
            for x in range(w):
                if px[y][x] and 0 <= x0 + x < 200 and 0 <= y0 + y < 200:
                    im.putpixel((x0 + x, y0 + y), (0, 0, 0))
    for name, group in [('out_usb', 'OUTPUT'), ('prof_1', 'PROFILE'), ('bat_80', 'BATTERY'),
                        ('sphere_1', 'SPHERE'), ('arc_4', 'ARC'), ('half_l_on', 'HALF_L'),
                        ('half_r_on', 'HALF_R'), ('cal_ready', 'CAL')]:
        put(name, group)
    x, y = place(cfg, 'TEMP')
    ImageDraw.Draw(im).text((x, y + 2), '31.4\u00b0C', fill='black')
    im.resize((600, 600), Image.NEAREST).save(shot)
    print('wrote', shot)
    return 0


if __name__ == '__main__':
    sys.exit(main())
