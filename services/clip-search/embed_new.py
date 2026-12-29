"""Embed new image uploads and add them to the clip-search data files.

    python embed_new.py [--days 14]     embed what isn't in ids.u32 yet
    python embed_new.py --check 50      re-embed 50 random known uploads and
                                        compare with their stored rows

Finds uploads on disk, under $TMBO_UPLOADS/YYYY/MM/DD/image/<id>_<name>, in
the dated folders of the last --days days. Any whose id isn't in ids.u32 gets
embedded with the image tower of the same CLIP model the text side uses, and
its rows are appended: vectors.f16 first, then ids.u32 (see server.py). The
systemd unit then reloads the service, which picks the new rows up without a
restart.

It doesn't look at MariaDB. Pending and deleted uploads that get embedded are
left out at search time by PHP, as everything is.

Reads and writes $CLIP_SEARCH_DATA:
  clip_image.onnx    image tower of ViT-B-32 / laion2b_s34b_b79k,
                     [n, 3, 224, 224] float32 -> [n, 512] L2-normalized float32
  vectors.f16, ids.u32   appended to
  embed_failed.u32   ids of uploads that couldn't be read, so they aren't
                     tried on every run

Preprocessing and tiling match the batch embedding in the tmbo-clip-search
repository (clip_search/embed.py and open_clip's transform for this model),
so new rows are comparable with the old ones. --check measures that.
"""
import argparse
import datetime
import fcntl
import os
import random
import re
import resource
import subprocess
import signal
import sys
import time

import numpy as np
import onnxruntime as ort
from PIL import Image, ImageFile

DATA = os.environ.get("CLIP_SEARCH_DATA", "data")
UPLOADS = os.environ.get("TMBO_UPLOADS", "../../offensive/uploads")
THREADS = int(os.environ.get("CLIP_SEARCH_THREADS", "1"))

DIM = 512
SIZE = 224
# open_clip's OPENAI_DATASET_MEAN / STD, which this model was trained with
MEAN = np.array([0.48145466, 0.4578275, 0.40821073], dtype=np.float32).reshape(3, 1, 1)
STD = np.array([0.26862954, 0.26130258, 0.27577711], dtype=np.float32).reshape(3, 1, 1)

# as clip_search/embed.py: a tall or wide image is cut into overlapping
# squares, each embedded as its own row
ASPECT_TILE_THRESHOLD = 2.0
TILE_OVERLAP = 0.15
MAX_TILES = 32
BATCH = 8  # tiles per inference call; bounds memory on very long images

# as clip_search/embed.py: salvage truncated uploads, and allow real
# panoramas past PIL's default without lifting the decompression-bomb guard
ImageFile.LOAD_TRUNCATED_IMAGES = True
Image.MAX_IMAGE_PIXELS = 300_000_000

NAME = re.compile(r"^(\d+)_")


def log(msg):
    print(msg, flush=True)


def tile(img):
    """clip_search/embed.py's tile_image(), but yielding one crop at a time,
    so a long image never has all its tiles in memory at once."""
    w, h = img.size
    short, long_ = min(w, h), max(w, h)
    if short == 0 or long_ / short <= ASPECT_TILE_THRESHOLD:
        yield img
        return
    step = max(int(short * (1 - TILE_OVERLAP)), 1)
    starts = list(range(0, long_ - short + 1, step))
    if starts[-1] != long_ - short:
        starts.append(long_ - short)
    if len(starts) > MAX_TILES:
        span = len(starts) - 1
        starts = [starts[round(i * span / (MAX_TILES - 1))] for i in range(MAX_TILES)]
    for s in starts:
        yield img.crop((0, s, w, s + short) if h > w else (s, 0, s + short, h))


def preprocess(img):
    """open_clip's eval transform for this model, without torch: torchvision
    Resize(224, bicubic) on the short side (the long side truncated, as
    torchvision computes it), CenterCrop(224), ToTensor, Normalize."""
    w, h = img.size
    if w <= h:
        size = (SIZE, int(SIZE * h / w))
    else:
        size = (int(SIZE * w / h), SIZE)
    if size != (w, h):
        img = img.resize(size, Image.BICUBIC)
    w, h = img.size
    top = int(round((h - SIZE) / 2.0))
    left = int(round((w - SIZE) / 2.0))
    img = img.crop((left, top, left + SIZE, top + SIZE))
    x = np.asarray(img, dtype=np.float32).transpose(2, 0, 1) / 255.0
    return (x - MEAN) / STD


def load(path):
    """Preprocessed tiles of the image at path, or None if it can't be read."""
    try:
        # Memory: the decoded image is the big cost (a 48MP phone photo is
        # ~140 MB as RGB), so keep only one copy of it. convert() copies
        # even an image that is already RGB, so skip it then, and crop tiles
        # one at a time.
        with Image.open(path) as img:
            img.load()
            if img.mode != "RGB":
                rgb = img.convert("RGB")
                img.close()  # frees the original's pixels now, not at the end of with
                img = rgb
            return [preprocess(t) for t in tile(img)]
    except Exception as e:
        log(f"can't read {path}: {e!r}")
        return None


def encode(session, tiles):
    out = []
    for i in range(0, len(tiles), BATCH):
        batch = np.stack(tiles[i:i + BATCH]).astype(np.float32)
        out.append(session.run(None, {"pixel_values": batch})[0])
    return np.concatenate(out).astype(np.float32)


def peak_mb():
    """Peak resident memory of this process so far, in MB."""
    peak = resource.getrusage(resource.RUSAGE_SELF).ru_maxrss  # KB; bytes on macOS
    return round(peak / (1024 * 1024 if sys.platform == "darwin" else 1024))


def read_u32(name):
    path = os.path.join(DATA, name)
    return np.fromfile(path, dtype="<u4") if os.path.exists(path) else np.zeros(0, dtype="<u4")


def candidates(days):
    """(id, path) of image uploads in the dated folders of the last days days
    (and tomorrow's, for clock and time zone slop)."""
    today = datetime.date.today()
    found = {}
    for n in range(-1, days + 1):
        d = today - datetime.timedelta(days=n)
        folder = os.path.join(UPLOADS, f"{d:%Y}", f"{d:%m}", f"{d:%d}", "image")
        try:
            names = os.listdir(folder)
        except FileNotFoundError:
            continue
        for name in names:
            m = NAME.match(name)
            path = os.path.join(folder, name)
            if m and os.path.isfile(path):
                found[int(m.group(1))] = path
    return sorted(found.items())


def session():
    opts = ort.SessionOptions()
    opts.intra_op_num_threads = THREADS
    opts.inter_op_num_threads = 1
    # Memory, measured on x86 Linux with the pinned onnxruntime: by default
    # loading the model alone takes ~670 MB, because it keeps a second,
    # repacked copy of the weights for faster matrix multiplies (on the Mac,
    # ~450 MB). That left too little of the unit's 800M for decoding a large
    # upload. Without prepacking, and without the allocator arena that only
    # grows, it is ~480 MB, and ~600 MB with a large photo decoded.
    opts.add_session_config_entry("session.disable_prepacking", "1")
    opts.enable_cpu_mem_arena = False
    return ort.InferenceSession(os.path.join(DATA, "clip_image.onnx"), opts,
                                providers=["CPUExecutionProvider"])


def append(path, array):
    with open(path, "ab") as f:
        f.write(array.tobytes())
        f.flush()
        os.fsync(f.fileno())


def repair():
    """Drop vector rows past the last id: left by a run that died between
    its two appends. The service never loaded them (it counts a row only
    once both files hold it), but the next append would pair them with the
    wrong ids."""
    vectors = os.path.join(DATA, "vectors.f16")
    rows = os.path.getsize(vectors) // (DIM * 2)
    ids = len(read_u32("ids.u32"))
    if ids > rows:
        sys.exit(f"ids.u32 has {ids} rows but vectors.f16 only {rows}; rebuild the data files")
    if rows > ids or os.path.getsize(vectors) % (DIM * 2):
        log(f"dropping {rows - ids} vector rows without ids")
        os.truncate(vectors, ids * DIM * 2)


def reload_service():
    """Tell the search service to load the new rows (what `systemctl reload
    clip-search` does, without needing root: it runs as the same user)."""
    try:
        pid = int(subprocess.run(["systemctl", "show", "-p", "MainPID", "--value", "clip-search"],
                                 capture_output=True, text=True, check=True).stdout.strip() or 0)
    except (OSError, subprocess.CalledProcessError, ValueError):
        pid = 0
    if pid:
        os.kill(pid, signal.SIGHUP)
        log("reloaded clip-search")
    else:
        log("clip-search isn't running; it will load the new rows when it starts")


def embed_new(days):
    repair()
    # .embed_current names the upload being embedded. If it's still there, the
    # last run was killed on that upload, most likely by the unit's memory cap
    # on an image too big to decode under it. Give up on that one, or every
    # run would die on it. (A run stopped or timed out by hand loses its
    # current upload the same way; rare, and it can be removed from
    # embed_failed.u32.) The last run's appended rows weren't loaded either.
    current = os.path.join(DATA, ".embed_current")
    died_on = None
    if os.path.exists(current):
        with open(current) as f:
            died_on = int(f.read().strip() or 0) or None
        if died_on:
            log(f"the last run died on upload {died_on}; not trying it again")
            append(os.path.join(DATA, "embed_failed.u32"), np.array([died_on], dtype="<u4"))
        os.remove(current)
    # numpy, not a Python set: a set of ~450k ids costs ~40 MB, and the heap
    # it leaves behind adds ~100 MB more to loading the model afterwards
    found = candidates(days)
    known = np.isin(np.array([i for i, _ in found], dtype="<u4"),
                    np.concatenate([read_u32("ids.u32"), read_u32("embed_failed.u32")]))
    todo = [c for c, k in zip(found, known) if not k]
    if not todo:
        log("nothing new")
        if died_on:
            reload_service()
        return
    log(f"{len(todo)} new uploads")
    sess = session()
    log(f"model loaded, peak {peak_mb()} MB")
    rows = images = 0
    t0 = time.monotonic()
    for upload, path in todo:
        with open(current, "w") as f:
            f.write(str(upload))
        tiles = load(path)
        if tiles is None:
            append(os.path.join(DATA, "embed_failed.u32"), np.array([upload], dtype="<u4"))
            continue
        vecs = encode(sess, tiles).astype("<f2")
        # vectors first, ids second, each whole: the service only counts a
        # row once both files hold it
        append(os.path.join(DATA, "vectors.f16"), vecs)
        append(os.path.join(DATA, "ids.u32"), np.full(len(vecs), upload, dtype="<u4"))
        rows += len(vecs)
        images += 1
        log(f"{upload}: {len(vecs)} rows, peak {peak_mb()} MB")
    os.remove(current)
    log(f"embedded {images} uploads as {rows} rows in {time.monotonic() - t0:.1f}s")
    if rows or died_on:
        reload_service()


def check(count, days):
    """Re-embed uploads already in the data files and compare with their
    stored rows: cosine similarity near 1 means the preprocessing and the
    ONNX export match the torch pipeline that built them."""
    ids = read_u32("ids.u32")
    rows_of = {}
    for row, upload in enumerate(ids.tolist()):
        if upload:
            rows_of.setdefault(upload, []).append(row)
    # uploads on disk with known rows: from the recent folders, or, for an
    # older sample, the dated folders of random ones
    pool = [(i, p) for i, p in candidates(days) if i in rows_of]
    if len(pool) < count:
        pool += sample_old(rows_of, count * 4)
    random.shuffle(pool)
    sess = session()
    sims = []
    with open(os.path.join(DATA, "vectors.f16"), "rb") as f:
        for upload, path in pool:
            if len(sims) >= count:
                break
            tiles = load(path)
            if tiles is None or len(tiles) != len(rows_of[upload]):
                continue
            new = encode(sess, tiles)
            for vec, row in zip(new, rows_of[upload]):
                f.seek(row * DIM * 2)
                old = np.fromfile(f, dtype="<f2", count=DIM).astype(np.float32)
                sims.append(float(vec @ old))
    if not sims:
        log("no uploads to check")
        sys.exit(1)
    sims = np.array(sims)
    log(f"{len(sims)} rows: cosine min {sims.min():.4f}, mean {sims.mean():.4f}")
    if sims.min() < 0.98:
        log("MISMATCH: new embeddings don't match the stored ones")
        sys.exit(1)
    log("ok")


def sample_old(rows_of, n):
    """Up to n (id, path) of known uploads found by walking random dated
    folders."""
    found = []
    years = sorted(d for d in os.listdir(UPLOADS) if d.isdigit())
    for _ in range(n * 5):
        if len(found) >= n:
            break
        y = random.choice(years)
        folder = os.path.join(UPLOADS, y)
        try:
            m = random.choice(os.listdir(folder))
            d = random.choice(os.listdir(os.path.join(folder, m)))
            folder = os.path.join(folder, m, d, "image")
            name = random.choice(os.listdir(folder))
        except (FileNotFoundError, NotADirectoryError, IndexError):
            continue
        match = NAME.match(name)
        if match and int(match.group(1)) in rows_of:
            found.append((int(match.group(1)), os.path.join(folder, name)))
    return found


def main():
    parser = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    parser.add_argument("--days", type=int, default=14,
                        help="how many days of upload folders to look through (default 14)")
    parser.add_argument("--check", type=int, metavar="N",
                        help="re-embed N known uploads and compare instead")
    args = parser.parse_args()

    # one run at a time: two appending at once would interleave rows
    with open(os.path.join(DATA, ".embed.lock"), "w") as lock:
        try:
            fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
        except BlockingIOError:
            log("another run is going; skipping")
            return
        if args.check:
            check(args.check, args.days)
        else:
            embed_new(args.days)


if __name__ == "__main__":
    main()
