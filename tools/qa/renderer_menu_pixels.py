"""Check menu content or the console's text and solid backdrop in renderer switch captures."""
import argparse
import json
from pathlib import Path
import sys


# Both the 720p stock layout and 4K GUI Scaler put the tool description
# and the first rows of Construction Props inside these two rectangles.
TOOL = (0.795, 0.134, 0.915, 0.458)
PROPS = (0.254, 0.112, 0.600, 0.268)
MENU_STEPS = ('start', 'off', 'settings', 'back', 'rapid')


def contrast(pixels, width, threshold):
    """Fraction of horizontal neighbours separated by at least threshold grey levels."""
    height = len(pixels) // width
    changes = 0
    for start in range(0, len(pixels), width):
        row = pixels[start:start + width]
        changes += sum(abs(a - b) >= threshold for a, b in zip(row, row[1:]))
    return changes / (height * (width - 1))


def measure(path):
    from PIL import Image

    with Image.open(path, formats=['PNG']) as image:
        w, h = image.size
        if (w, h) not in ((1280, 720), (3840, 2160)):
            raise ValueError(f'{path.name} has no calibrated menu regions for {w}x{h}')

        def region(box):
            left, top, right, bottom = box
            area = image.crop((round(w * left), round(h * top), round(w * right), round(h * bottom)))
            return area.convert('L').tobytes(), area.width

        page, pw = region(TOOL)
        props, iw = region(PROPS)

    # A white page with a checkbox and separators is still an empty page.
    # An intact page with an empty creation menu is a separate failure.
    white = sum(x >= 230 for x in page) / len(page)
    labels = contrast(page, pw, 70)
    icons = contrast(props, iw, 36)
    return dict(shot=path.name, white=round(white, 4), label_edges=round(labels, 4),
                prop_edges=round(icons, 4), passed=white >= 0.40 and labels >= 0.02 and icons >= 0.02)


def measure_console(path, bounds):
    """A populated console must contain both lettering and a mostly uniform dark field."""
    from PIL import Image

    with Image.open(path, formats=['PNG']) as image:
        x, y, width, height = bounds
        if x < 0 or y < 0 or width < 32 or height < 32 or x + width > image.width or y + height > image.height:
            raise ValueError(f'Invalid console region for {path.name}')
        histogram = image.crop((x, y, x + width, y + height)).convert('L').histogram()
    total = width * height
    # Both the fixed and programmable paths can dither the background.
    backdrop = max(sum(histogram[i:i + 7]) for i in range(16, 110)) / total
    lettering = sum(histogram[150:]) / total
    return dict(shot=path.name, backdrop=round(backdrop, 4), lettering=round(lettering, 4),
                passed=backdrop >= 0.55 and lettering >= 0.001)


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--console', type=int, nargs=4, metavar=('X', 'Y', 'WIDTH', 'HEIGHT'),
                        help='check an interior region of the populated console in each given PNG')
    parser.add_argument('captures', nargs='+', type=Path,
                        help='renderer_switch_probe session directory or individual open-menu PNGs')
    args = parser.parse_args(argv)
    shots = []
    for path in args.captures:
        if path.is_dir():
            if args.console:
                parser.error('give individual console PNGs')
            shots.extend(path / f'shot-{i:02d}-{label}.png' for i, label in enumerate(MENU_STEPS, 1))
        else:
            shots.append(path)
    try:
        results = [measure_console(path, args.console) if args.console else measure(path) for path in shots]
    except (ImportError, ValueError, OSError) as problem:
        print(problem, file=sys.stderr)
        return 2
    print(json.dumps(results, indent=2))
    return 0 if all(row['passed'] for row in results) else 1


if __name__ == '__main__':
    sys.exit(main())
