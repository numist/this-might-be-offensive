"""Text-to-image search over tmbo's CLIP embeddings.

GET /search?q=<text>&k=<n>  ->  {"ids": [upload ids, best first], "scores": [...]}
GET /health                 ->  {"rows": ..., "images": ...}

It only answers "which uploads look like this text". The PHP side loads those
uploads from MySQL, so squelch, NSFW and deleted filtering stay where they are.

Reads from $CLIP_SEARCH_DATA:
  clip_text.onnx                text tower of ViT-B-32 / laion2b_s34b_b79k,
                                [n, 77] int64 -> [n, 512] L2-normalized float32
  bpe_simple_vocab_16e6.txt.gz  open_clip's tokenizer vocabulary
  vectors.f16                   raw little-endian float16, 512 per row (1 KiB),
                                L2-normalized image tiles, no header
  ids.u32                       little-endian uint32 upload id per row; 0 = unknown

A tall or wide image has several rows (tiles) under one id, so a search
over-fetches rows and keeps each upload's best tile.

Both files only grow. Whatever embeds new uploads appends to vectors.f16
first and ids.u32 second, then sends SIGHUP (systemctl reload), and the
service adds the rows past the ones it has. A row counts once both files hold
it whole, so a reload in the middle of an append picks up the rest next time.
To replace the files outright, restart the service.
"""
import json
import os
import signal
import sys
import time
from collections import OrderedDict
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from threading import Lock, Thread
from urllib.parse import parse_qs, urlparse

import faiss
import numpy as np
import onnxruntime as ort

from tokenizer import Tokenizer

DATA = os.environ.get("CLIP_SEARCH_DATA", "data")
HOST = os.environ.get("CLIP_SEARCH_HOST", "127.0.0.1")
PORT = int(os.environ.get("CLIP_SEARCH_PORT", "8737"))
THREADS = int(os.environ.get("CLIP_SEARCH_THREADS", "1"))
# "f32" or "fp16"; see Searcher.__init__
INDEX = os.environ.get("CLIP_SEARCH_INDEX", "f32")

MAX_K = 200
MAX_QUERY = 300  # characters; CLIP only reads 77 tokens anyway
CHUNK = 32768
DIM = 512
ROW_BYTES = DIM * 2


def log(msg):
    print(msg, file=sys.stderr, flush=True)


class Searcher:
    def __init__(self, data):
        t0 = time.monotonic()
        self.tokenize = Tokenizer(os.path.join(data, "bpe_simple_vocab_16e6.txt.gz"))

        # onnxruntime 1.32's Linux build sends usage telemetry to Microsoft
        # unless told not to (the unit also sets ORT_DISABLE_TELEMETRY=1).
        ort.disable_telemetry_events()
        opts = ort.SessionOptions()
        opts.intra_op_num_threads = THREADS
        opts.inter_op_num_threads = 1
        self.session = ort.InferenceSession(
            os.path.join(data, "clip_text.onnx"), opts, providers=["CPUExecutionProvider"])
        self.input_name = self.session.get_inputs()[0].name

        # Exact inner-product search. "f32" holds the vectors as float32
        # (~930 MB for 452k rows) and searches in ~200 ms on a CPU without
        # AVX, like production's Xeon E5530. "fp16" holds them as float16,
        # half the memory, but faiss has to convert each one in software on
        # such a CPU, so a search takes ~1.5 s there (~15 ms on a CPU with
        # AVX2 and F16C). Rows are read a chunk at a time, rather than
        # mapped, so the file is never resident whole next to the index.
        faiss.omp_set_num_threads(THREADS)
        if INDEX == "f32":
            self.index = faiss.IndexFlatIP(DIM)
        elif INDEX == "fp16":
            self.index = faiss.IndexScalarQuantizer(DIM, faiss.ScalarQuantizer.QT_fp16, faiss.METRIC_INNER_PRODUCT)
        else:
            raise SystemExit(f"CLIP_SEARCH_INDEX must be f32 or fp16, not {INDEX!r}")
        self.ids = np.zeros(0, dtype="<u4")
        self.images = 0
        self.cache = OrderedDict()
        self.cache_lock = Lock()
        # Searches and adds take turns: faiss doesn't allow an add during a
        # search, and one search at a time keeps the service to one core.
        self.index_lock = Lock()
        self.load_lock = Lock()
        added = self.load_new()
        log(f"loaded {added} rows, {self.images} images in {time.monotonic() - t0:.1f}s")

    def load_new(self):
        """Add rows appended since the last load; returns how many."""
        with self.load_lock:
            ids = np.fromfile(os.path.join(DATA, "ids.u32"), dtype="<u4")
            path = os.path.join(DATA, "vectors.f16")
            have = self.index.ntotal
            rows = min(len(ids), os.path.getsize(path) // ROW_BYTES)
            if rows < have:
                log(f"data files shrank to {rows} rows from {have}; restart to replace them")
                return 0
            with open(path, "rb") as f:
                f.seek(have * ROW_BYTES)
                for start in range(have, rows, CHUNK):
                    n = min(CHUNK, rows - start)
                    chunk = np.fromfile(f, dtype="<f2", count=n * DIM).reshape(n, DIM).astype(np.float32)
                    with self.index_lock:
                        # ids first, so a search never sees a row without one
                        self.ids = ids[:start + n]
                        self.index.add(chunk)
            known = self.ids[self.ids != 0]
            self.images = len(np.unique(known))
            return rows - have

    def reload(self):
        try:
            t0 = time.monotonic()
            added = self.load_new()
            log(f"reload: added {added} rows, {self.index.ntotal} rows, {self.images} images in {time.monotonic() - t0:.1f}s")
        except Exception as e:  # keep serving what's loaded
            log(f"reload failed: {e!r}")

    def embed(self, text):
        with self.cache_lock:
            hit = self.cache.get(text)
            if hit is not None:
                self.cache.move_to_end(text)
                return hit
        vec = self.session.run(None, {self.input_name: self.tokenize(text)})[0]
        with self.cache_lock:
            self.cache[text] = vec
            if len(self.cache) > 1000:
                self.cache.popitem(last=False)
        return vec

    def search(self, text, k):
        query = self.embed(text)
        fetch = k * 8
        while True:
            with self.index_lock:
                total = self.index.ntotal
                scores, rows = self.index.search(query, min(fetch, total))
                ids_now = self.ids
            ids, best = [], []
            seen = set()
            for score, row in zip(scores[0], rows[0]):
                if row < 0:
                    break
                upload = int(ids_now[row])
                if upload == 0 or upload in seen:
                    continue
                seen.add(upload)
                ids.append(upload)
                best.append(round(float(score), 4))
                if len(ids) == k:
                    return ids, best
            if fetch >= total:
                return ids, best
            fetch *= 4


class Handler(BaseHTTPRequestHandler):
    searcher = None

    def reply(self, status, body):
        data = json.dumps(body).encode()
        self.send_response(status)
        self.send_header("Content-Type", "application/json")
        self.send_header("Content-Length", str(len(data)))
        self.end_headers()
        self.wfile.write(data)

    def do_GET(self):
        url = urlparse(self.path)
        args = parse_qs(url.query)
        if url.path == "/health":
            return self.reply(200, {"rows": self.searcher.index.ntotal, "images": self.searcher.images})
        if url.path != "/search":
            return self.reply(404, {"error": "not found"})

        q = " ".join(args.get("q", [""])[0].split())[:MAX_QUERY]
        if not q:
            return self.reply(400, {"error": "q is required"})
        try:
            k = max(1, min(MAX_K, int(args.get("k", ["50"])[0])))
        except ValueError:
            return self.reply(400, {"error": "k must be an integer"})

        t0 = time.monotonic()
        ids, scores = self.searcher.search(q, k)
        self.reply(200, {"ids": ids, "scores": scores, "ms": round((time.monotonic() - t0) * 1000, 1)})

    def log_message(self, fmt, *args):
        pass  # queries are user text; don't write them to the journal


def main():
    # Installed before loading, so a reload during startup doesn't kill the
    # service (SIGHUP's default); there is nothing to add until it has loaded.
    def on_hup(*_):
        if Handler.searcher is not None:
            Thread(target=Handler.searcher.reload, daemon=True).start()
    signal.signal(signal.SIGHUP, on_hup)
    Handler.searcher = Searcher(DATA)
    server = ThreadingHTTPServer((HOST, PORT), Handler)
    server.daemon_threads = True
    log(f"listening on {HOST}:{PORT}")
    server.serve_forever()


if __name__ == "__main__":
    main()
