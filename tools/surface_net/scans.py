"""Fetches the CC0 material scans of ambientCG and Poly Haven (1K) and keeps each as 512x512x7 uint8.

Channels: colour (3), slopes of the DirectX normal map (2, 127.5 = 0, 42.5 a unit), roughness, metal.
"""
import argparse
import concurrent.futures as cf
import io
import json
import os
import re
import time
import zipfile

import numpy as np
import requests
from PIL import Image

S = 512
UA = {'User-Agent': 'pbr-map-research/1.0'}


def get(u, js=False, tries=4):
    for k in range(tries):
        try:
            r = requests.get(u, headers=UA, timeout=60)
            if r.status_code == 200:
                return r.json() if js else r.content
        except Exception:
            pass
        time.sleep(1.5 * (k + 1))


def log(*a):
    print(*a, flush=True)


def img(b, mode):
    return np.asarray(Image.open(io.BytesIO(b)).convert(mode).resize((S, S), Image.BOX), np.float32)


def pack(out, name, cat, col, nor, rough, metal, gl=False, kind='tex'):
    """Saves one scan and returns its entry in the list."""
    o = np.zeros((S, S, 7), np.uint8)
    o[..., :3] = np.clip(col + .5, 0, 255)
    if nor is not None:
        n = nor / 127.5 - 1
        z = np.maximum(n[..., 2], .1)
        sy = n[..., 1] / z
        o[..., 3] = np.clip(n[..., 0] / z * 42.5 + 127.5, 0, 255)
        # OpenGL normal maps point the other way in y
        o[..., 4] = np.clip((-sy if gl else sy) * 42.5 + 127.5, 0, 255)
    else:
        o[..., 3:5] = 127
    o[..., 5] = np.clip(rough + .5, 0, 255) if rough is not None else 0
    o[..., 6] = np.clip(metal + .5, 0, 255) if metal is not None else 0
    safe = re.sub(r'\W', '_', name)
    np.save('%s/%s.npy' % (out, safe), o)
    return dict(name=safe, cat=cat, kind=kind, rough=rough is not None, nor=nor is not None, metal=metal is not None)


def acg(out, a):
    """One ambientCG material: its entry, None when it lacks maps, or the error as text."""
    try:
        d = a['downloadFolders']['default']['downloadFiletypeCategories']['zip']['downloads']
        found = ([x for x in d if x['attribute'] == '1K-JPG']
                 or [x for x in d if x['attribute'].startswith('1K')])
        if not found:
            return None
        z = zipfile.ZipFile(io.BytesIO(get(found[0].get('fullDownloadPath') or found[0]['downloadLink'])))
        f = {re.sub(r'.*_', '', n.rsplit('.', 1)[0]).lower(): n
             for n in z.namelist() if n.lower().endswith(('.jpg', '.png'))}
        if 'color' not in f or 'roughness' not in f:
            return None
        n = f.get('normaldx') or f.get('normalgl')
        return pack(out,
                    'acg_' + a['assetId'],
                    a.get('displayCategory') or re.sub(r'\d.*', '', a['assetId']),
                    img(z.read(f['color']), 'RGB'),
                    img(z.read(n), 'RGB') if n else None,
                    img(z.read(f['roughness']), 'L'),
                    img(z.read(f['metalness']), 'L') if 'metalness' in f else None,
                    gl='normaldx' not in f)
    except Exception as e:
        return 'acg %s %r' % (a.get('assetId'), e)


def ph(out, t):
    """One Poly Haven asset, with the same answers as acg()."""
    i, info, kind = t
    try:
        f = get('https://api.polyhaven.com/files/' + i, True)
        low = {k.lower(): v for k, v in f.items()}

        def u(*n):
            for k in n:
                v = low.get(k)
                if v and '1k' in v:
                    e = v['1k']
                    e = e.get('jpg') or e.get('png')
                    if e:
                        return e['url']

        c = u('diffuse', 'diff', 'col_01', 'coll1', 'color', 'col 01', 'coll 1')
        r = u('rough', 'roughness')
        arm = u('arm')
        n = u('nor_dx')
        g = u('nor_gl')
        m = u('metal', 'metallic', 'metalness')
        if not c or not (r or arm):
            return None
        R = img(get(r), 'L') if r else None
        Mt = img(get(m), 'L') if m else None
        if R is None or (Mt is None and arm):
            # "arm" packs occlusion, roughness and metal into one picture
            A = img(get(arm), 'RGB')
            R = A[..., 1] if R is None else R
            Mt = A[..., 2] if Mt is None else Mt
        return pack(out,
                    'ph_' + i,
                    '|'.join(info.get('categories', []) + info.get('tags', [])[:12]),
                    img(get(c), 'RGB'),
                    img(get(n or g), 'RGB') if (n or g) else None,
                    R,
                    Mt,
                    gl=not n,
                    kind=kind)
    except Exception as e:
        return 'ph %s %r' % (i, e)


def save(M, path):
    with open(path, 'w') as f:
        json.dump(M, f)


def main(out, list_path):
    os.makedirs(out, exist_ok=True)
    t0 = time.time()
    M = []
    bad = 0
    A = []
    while True:
        j = get('https://ambientcg.com/api/v2/full_json?type=Material&sort=Alphabet&limit=100&offset=%d'
                '&include=downloadData,displayData,tagData' % len(A), True)
        if not j or not j.get('foundAssets'):
            break
        A += j['foundAssets']
        if len(j['foundAssets']) < 100:
            break
    textures = get('https://api.polyhaven.com/assets?type=textures', True) or {}
    models = get('https://api.polyhaven.com/assets?type=models', True) or {}
    P = [(k, v, 'tex') for k, v in textures.items()] + [(k, v, 'model') for k, v in models.items()]
    log('ambientCG', len(A), 'Poly Haven', len(P), round(time.time() - t0))
    jobs = [(acg, a) for a in A] + [(ph, p) for p in P]
    with cf.ThreadPoolExecutor(40) as ex:
        F = [ex.submit(f, out, a) for f, a in jobs]
        for k, r in enumerate(cf.as_completed(F)):
            r = r.result()
            if isinstance(r, dict):
                M.append(r)
            else:
                bad += 1
                if isinstance(r, str) and bad < 12:
                    log(r)
            if k % 200 == 0:
                log(k, 'of', len(F), 'kept', len(M), 'left out', bad, '%.0f s' % (time.time() - t0))
                save(M, list_path)
    save(M, list_path)
    log('DONE', len(M), '%.0f s' % (time.time() - t0))


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description='Fetch the CC0 material scans.')
    parser.add_argument('--scans', default='/content/cc0', help='folder for the scans')
    parser.add_argument('--scan-list', default='/content/cc0.json', help='list of the scans kept')
    args = parser.parse_args()
    main(args.scans, args.scan_list)
