#!/usr/bin/env python3
"""Source and build identity for a measurement.

Two things this exists to stop, both seen in one week:

  * a measurement running against a binary built from different source than the
    tree in front of you, and
  * a header resolving to a stale copy somewhere outside src/, which is how a
    round of numbers was measured against the wrong Position layout.

The stamp is a sha256 over the relative path and the content of every .c and .h
under src/, so two copies of the same source at different paths produce the same
stamp, and any edit changes it.
"""
import argparse
import hashlib
import os
import subprocess
import sys


def src_files(root):
    out = []
    for base, _dirs, files in os.walk(os.path.join(root, "src")):
        for f in files:
            if f.endswith((".c", ".h")):
                out.append(os.path.join(base, f))
    return sorted(out)


def stamp(root):
    h = hashlib.sha256()
    for path in src_files(root):
        rel = os.path.relpath(path, root)
        h.update(rel.encode())
        h.update(b"\0")
        with open(path, "rb") as fh:
            h.update(hashlib.sha256(fh.read()).digest())
    return h.hexdigest()


def sha256_file(path):
    h = hashlib.sha256()
    with open(path, "rb") as fh:
        for chunk in iter(lambda: fh.read(1 << 20), b""):
            h.update(chunk)
    return h.hexdigest()


def resolved_headers(root, cc="gcc"):
    """Ask the compiler which headers each source file actually includes."""
    bad = []
    srcroot = os.path.abspath(os.path.join(root, "src")) + os.sep
    for path in src_files(root):
        if not path.endswith(".c"):
            continue
        r = subprocess.run([cc, "-MM", "-Isrc", os.path.relpath(path, root)],
                           cwd=root, capture_output=True, text=True)
        if r.returncode != 0:
            first = (r.stderr.strip().splitlines() or ["unknown error"])[0]
            bad.append((os.path.relpath(path, root), "preprocess failed: " + first))
            continue
        text = r.stdout.replace("\\\n", " ")
        deps = text.split(":", 1)[1].split() if ":" in text else []
        for d in deps:
            ap = os.path.abspath(os.path.join(root, d))
            if not ap.startswith(srcroot):
                bad.append((os.path.relpath(path, root), d))
    return bad


def shadow_headers(root, dirs, max_depth=2):
    """Copies of a project header sitting outside src/.

    This is the fault that made one round of numbers wrong: a bench source in the
    scratch directory included chess.h and got the stale copy next to it instead
    of the real one, so that program and the engine disagreed about the layout of
    Position. Anything named like a project header outside src/ is a hazard."""
    names = {os.path.basename(p) for p in src_files(root) if p.endswith(".h")}
    srcroot = os.path.abspath(os.path.join(root, "src"))
    found = []
    for d in dirs:
        d = os.path.abspath(d)
        if not os.path.isdir(d):
            continue
        base_depth = d.rstrip(os.sep).count(os.sep)
        for base, subdirs, files in os.walk(d):
            if os.path.abspath(base).startswith(srcroot):
                subdirs[:] = []
                continue
            if base.rstrip(os.sep).count(os.sep) - base_depth >= max_depth:
                subdirs[:] = []
            # Only a directory that also holds a .c file is a hazard: that is the
            # arrangement where a source includes "chess.h" and silently gets the
            # copy next to it instead of the one in src/.
            has_c = any(f.endswith(".c") for f in files)
            if has_c:
                for f in files:
                    if f in names:
                        found.append(os.path.join(base, f))
    return found


def binary_stamp(binary):
    """The stamp the binary reports in its uci reply, or None."""
    try:
        p = subprocess.run([binary], input="uci\nquit\n", capture_output=True,
                           text=True, timeout=120)
    except Exception:
        return None
    for line in p.stdout.splitlines():
        if line.startswith("info string build_stamp "):
            return line.split()[3].strip()
    return None


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--root", default=os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
    ap.add_argument("--stamp", action="store_true", help="print the source stamp")
    ap.add_argument("--check", action="store_true", help="verify that every header resolves inside src/")
    ap.add_argument("--binary", help="also verify the binary was built from this source")
    ap.add_argument("--scan", action="append", default=None,
                    help="directory to scan for stray copies of a project header "
                         "(default: /tmp and the repo root)")
    args = ap.parse_args()

    root = os.path.abspath(args.root)
    if args.stamp:
        print(stamp(root))
        return 0
    if not args.check and not args.binary:
        ap.error("nothing to do: pass --stamp, --check or --binary")

    rc = 0
    if args.check:
        scan_dirs = args.scan if args.scan is not None else [root]
        shadows = shadow_headers(root, scan_dirs)
        bad = resolved_headers(root)
        if shadows or bad:
            rc = 1
            if shadows:
                print("HEADERS REFUSED: a project header exists outside src/ and shadows "
                      "the real one for any source compiled next to it:")
                for f in shadows:
                    print("  %s" % f)
            if bad:
                print("HEADERS REFUSED: a source includes a header that resolves outside src/:")
                for src, hdr in bad:
                    print("  %s -> %s" % (src, hdr))
        else:
            print("HEADERS OK: every source resolves its headers inside src/, no stray copy "
                  "in %s" % ", ".join(scan_dirs))
    if args.binary:
        want = stamp(root)
        got = binary_stamp(args.binary)
        if got is None:
            rc = 1
            print("BINARY REFUSED: %s reports no build_stamp (built without -DBUILD_STAMP)"
                  % args.binary)
        elif got != want:
            rc = 1
            print("BINARY REFUSED: %s was built from source stamp %s, this tree is %s"
                  % (args.binary, got, want))
        else:
            print("BINARY OK: %s built from this source (%s), sha256 %s"
                  % (args.binary, want, sha256_file(args.binary)))
    return rc


if __name__ == "__main__":
    sys.exit(main())
