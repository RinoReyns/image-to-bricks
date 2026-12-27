# corgi

A standing corgi as a coloured 3D model (`corgi.glb`, y up, 0.3 units tall), made by `images_to_model.py` from three
photos of the project owner's own dog (front, left, right; the photos are not in the repo). Build it in bricks:

```
python model_to_bricks.py models/corgi/corgi.glb --rotate-x 90 --front down --pdf --outdir out_corgi_1 --target-studs 18 --base 2 --voxel-supersample 3 --colors "Nougat,Medium Nougat,Light Nougat,Tan,Dark Tan,Bright Light Orange,Dark Orange,Reddish Brown,White,Black" --cleanup-small --fill-pinholes 3 --merge-plates
```

With these options the build has about 555 pieces on a base and is structurally sound (one connected assembly, no
large single-stud joints).

## Licence

The model is shared under **CC BY-NC 4.0** (https://creativecommons.org/licenses/by-nc/4.0/): credit "RinoReyns",
no commercial use. Keep `NOTICE.md` with the model and show its required credits ("Built with DINOv3") wherever the
model or images of it are shown. `NOTICE.md` and `PROVENANCE.json` list every model and library used to make it.

How it was made: `--shape-fit` (one watertight piece; the side photos show another head pose and were skipped, see
`docs/images_to_model/QUALITY_PLAN.md` 4a).
