# clip-search

Text-to-image search for tmbo. Search text goes through CLIP's text encoder
(ViT-B-32, laion2b_s34b_b79k, exported to ONNX) and is matched against a CLIP
embedding of every image. The response holds upload ids only, and PHP loads and
filters those uploads as it does everywhere else.

    GET /search?q=a+dog+on+a+beach&k=50   {"ids": [...], "scores": [...], "ms": ...}
    GET /health                           {"rows": 460747, "images": 377737}

`k` is capped at 200. Wide and tall images are embedded as several tiles, so
the service ranks each upload by its best tile.

Data files live in `$CLIP_SEARCH_DATA` and are built from the
tmbo-clip-search repository (the embeddings and the ONNX export live there,
not here). See `server.py` for their formats and DEPLOYING for installing it.

`vectors.f16` and `ids.u32` are append-only. To add new images, append their
rows to `vectors.f16`, then their ids to `ids.u32`, then `systemctl reload
clip-search`; the service adds the new rows while it keeps answering.
`embed_new.py` does that for new uploads, run every 15 minutes by
`clip-search-embed.timer`: it embeds images in recent upload folders whose ids
aren't in `ids.u32` yet, using the image tower exported to `clip_image.onnx`
with the same preprocessing and tiling as the batch embedding, and reloads the
service. `embed_new.py --check 50` re-embeds known uploads and compares them
with their stored rows. To turn
an older `vectors.f16.npy` into `vectors.f16`, drop its header:

    python3 -c "import numpy as np; np.load('vectors.f16.npy').astype('<f2').tofile('vectors.f16')"

It runs on one thread and one search at a time, so it never uses more than one
core.

Measured with the full index (452k to 461k rows). `CLIP_SEARCH_INDEX` picks how the vectors are held in memory: `f32` (default) or `fp16`.

| | |
|---|---|
| Resident memory, fp16 index | ~910 MB (1.1 GB peak while loading) |
| Resident memory, f32 index (default) | ~1.4 GB (estimated) |
| Load time | ~5 s; ~19 s on production's Xeon E5530 |
| Uncached query, 2 threads, 2.1 GHz Xeon with AVX2, fp16 | ~110 ms (encode ~45, search ~65) |
| Uncached query, 1 thread, Xeon E5530 (no AVX) | encode ~650 ms; search ~200 ms f32, ~1.5 s fp16 |
| Repeated query | encode skipped (LRU of 1,000 query vectors) |
| Agreement with the torch pipeline | same top-1 on all 29 eval queries, 140/142 of their top-5 |

`tokenizer.py` is open_clip's tokenizer without the torch dependency. Its output
has to match open_clip's exactly, because the model reads the embedding at the
end-of-text position.
