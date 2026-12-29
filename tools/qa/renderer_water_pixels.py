"""Check for local changes in reflected light in renderer_water_probe captures."""
import argparse
import json
from pathlib import Path
import sys


def changes(first, second):
    """Count pixels with at least one RGB channel moving by more than 25."""
    from PIL import Image, ImageChops

    with Image.open(first, formats=['PNG']) as a, Image.open(second, formats=['PNG']) as b:
        if a.size != (1280, 720) or b.size != a.size:
            raise ValueError('Expected 1280 x 720 water probe frames')
        diff = ImageChops.difference(a.convert('RGB'), b.convert('RGB'))
        red, green, blue = diff.split()
        largest = ImageChops.lighter(red, ImageChops.lighter(green, blue))
        # Equal regions around the two impulse positions in the fixed camera.
        return {name: sum(largest.crop((x - 105, 294, x + 105, 426)).histogram()[26:])
                for name, x in (('left', 452), ('right', 828))}


def measure(directory):
    def frames(a, b):
        return changes(directory / f'shot-{a}.png', directory / f'shot-{b}.png')

    baseline = frames('01-baseline', '02-reference')
    results = []
    for before, after, side in (('02-reference', '03-left', 'left'),
                                ('05-quiet', '06-right', 'right'),
                                ('10-returned', '11-again', 'left')):
        counts = frames(before, after)
        other = 'right' if side == 'left' else 'left'
        # Reject a still image, ordinary motion in the water texture and a
        # scene-wide change such as a renderer switch or a menu opening.
        passed = counts[side] > max(2000, 3 * baseline[side], 3 * counts[other])
        results.append(dict(shot=after, side=side, changed=counts, passed=passed))
    return dict(baseline=baseline, impacts=results, passed=all(r['passed'] for r in results))


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('directory', type=Path, help='session directory containing the water captures')
    args = parser.parse_args(argv)
    try:
        result = measure(args.directory)
    except (OSError, ValueError, ImportError) as problem:
        print(problem, file=sys.stderr)
        return 2
    print(json.dumps(result, indent=2))
    return 0 if result['passed'] else 1


if __name__ == '__main__':
    sys.exit(main())
