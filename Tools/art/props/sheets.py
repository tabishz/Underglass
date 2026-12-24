"""Assemble preview tiles into Art/Preview/props/sheet_NN.png, six per sheet, 1280 wide. Run with system Python (PIL)."""
import json, os
from PIL import Image, ImageDraw, ImageFont

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), '..', '..', '..'))
TILES = (__import__('os').environ.get('UG_SCRATCH','_scratch')+'/props/tiles')
OUT = f'{ROOT}/Art/Preview/props'
os.makedirs(OUT, exist_ok=True)
man = json.load(open(f'{ROOT}/Art/Export/props/manifest.json'))
font = None
for _p in ('arial.ttf', '/System/Library/Fonts/Supplemental/Arial.ttf', 'C:/Windows/Fonts/arial.ttf'):
    try: font = ImageFont.truetype(_p, 17); break
    except OSError: pass
if font is None: font = ImageFont.load_default()
names = [e for e in man if os.path.exists(f"{TILES}/{e['name']}.png")]
for s in range((len(names) + 5) // 6):
    sheet = Image.new('RGB', (1280, 1440), (20, 20, 20))
    d = ImageDraw.Draw(sheet)
    for i, e in enumerate(names[s * 6:s * 6 + 6]):
        x, y = (i % 2) * 640, (i // 2) * 480
        sheet.paste(Image.open(f"{TILES}/{e['name']}.png").convert('RGB'), (x, y))
        sz = ' x '.join(f'{v:g}' for v in e['size_m'])
        d.text((x + 8, y + 6), f"{e['name']}   {sz} m   {e['tris'] // 1000}k tris", font=font, fill=(255, 255, 255),
               stroke_width=2, stroke_fill=(0, 0, 0))
    sheet.save(f'{OUT}/sheet_{s + 1:02d}.png')
    print(f'sheet_{s + 1:02d}', [e['name'] for e in names[s * 6:s * 6 + 6]])
