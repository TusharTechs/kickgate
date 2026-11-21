#!/usr/bin/env python3
"""Clean-room check: how similar is our i6300esb backend to the Linux driver?

    similarity-check.py <ours.c> <linux-i6300esb.c>

Compares token 5-gram sets (identifiers, keywords, numbers; comments and whitespace
removed) and reports the Jaccard similarity and the longest common token run. The
Linux source is fetched by the caller for comparison only and is never committed.
"""
import re
import sys

TOK = re.compile(r"[A-Za-z_][A-Za-z0-9_]*|0x[0-9a-fA-F]+|\d+|[{}()\[\];,=+\-*/<>&|!~^%?:.]")


def tokens(path):
    src = open(path, errors="replace").read()
    src = re.sub(r"/\*.*?\*/", " ", src, flags=re.S)
    src = re.sub(r"//[^\n]*", " ", src)
    src = re.sub(r"#\s*include[^\n]*", " ", src)
    return TOK.findall(src)


def grams(t, n=5):
    return {tuple(t[i:i + n]) for i in range(len(t) - n + 1)}


def longest_common_run(a, b):
    best, prev = 0, [0] * (len(b) + 1)
    for i in range(1, len(a) + 1):
        cur = [0] * (len(b) + 1)
        ai = a[i - 1]
        for j in range(1, len(b) + 1):
            if ai == b[j - 1]:
                cur[j] = prev[j - 1] + 1
                if cur[j] > best:
                    best = cur[j]
        prev = cur
    return best


def main() -> int:
    a, b = tokens(sys.argv[1]), tokens(sys.argv[2])
    ga, gb = grams(a), grams(b)
    j = len(ga & gb) / max(1, len(ga | gb))
    print(f'{{"ours_tokens":{len(a)},"linux_tokens":{len(b)},"jaccard_5gram":{j:.4f},'
          f'"shared_5grams":{len(ga & gb)},"longest_common_token_run":{longest_common_run(a, b)}}}')
    return 0


if __name__ == "__main__":
    sys.exit(main())
