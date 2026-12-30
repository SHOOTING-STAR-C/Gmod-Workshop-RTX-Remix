"""Exports the network and writes what the exported one says of the reviewed textures."""
import argparse
import io
import json
import zipfile

import numpy as np
import torch
from PIL import Image

import export


def main(src, net_file, reviewed, out):
    run = export.main(src, net_file)
    z = zipfile.ZipFile(reviewed)
    index = json.loads(z.read('index.json'))
    keys = list(index)
    P = []
    M = []
    R = []
    with torch.no_grad():
        for i in range(0, len(keys), 64):
            stack = np.stack([np.asarray(Image.open(io.BytesIO(z.read(k + '.jpg'))).convert('RGB'))
                              for k in keys[i:i + 64]])
            x = torch.from_numpy(stack).permute(0, 3, 1, 2).float() / 255
            planes, whole = run(x)
            # planes: 18 families, then metal and roughness
            P.append(torch.softmax(whole + planes[:, :18].mean((2, 3)), 1))
            M.append((torch.sigmoid(planes[:, 18]) > .6).float().mean((1, 2)))
            R.append(torch.sigmoid(planes[:, 19]).mean((1, 2)))
    np.savez_compressed(out,
                        keys=np.array(keys),
                        P=torch.cat(P).numpy().astype(np.float32),
                        M=torch.cat(M).numpy(),
                        R=torch.cat(R).numpy())
    print('DUMPED', len(keys))


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description='Judge the reviewed textures with the exported network.')
    parser.add_argument('src', help='the trained network, .pt')
    parser.add_argument('--net-file', default='/content/rtx_surface_net.dat', help='the exported file, written')
    parser.add_argument('--reviewed', default='/content/corpus256.zip', help='archive of reviewed textures')
    parser.add_argument('--out', default='/content/pred.npz', help='the judgements, written')
    args = parser.parse_args()
    main(args.src, args.net_file, args.reviewed, args.out)
