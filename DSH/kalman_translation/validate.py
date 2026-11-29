#!/usr/bin/env python3
"""Validate translation output for one batch: id coverage + math token fidelity."""
import json, re, sys, collections

TOK = re.compile(r'⟦[^⟧]+⟧')

def validate(batch_path, out_path):
    batch = json.load(open(batch_path))
    out = json.load(open(out_path))
    problems = []
    for p in batch:
        for u in p['units']:
            uid = u['id']
            if uid not in out:
                problems.append(f'MISSING {uid}')
                continue
            src = u['text']
            dst = out[uid]
            a = collections.Counter(TOK.findall(src))
            b = collections.Counter(TOK.findall(dst))
            if a != b:
                problems.append(f'TOKEN {uid}: src {dict(a)} -> dst {dict(b)}')
            if not re.search(r'[\u4e00-\u9fff]', dst) and re.search(r'[A-Za-z]{3,}', src):
                problems.append(f'NOCHINESE {uid}: {src[:60]!r} -> {dst[:60]!r}')
            if len(dst) > max(60, len(src) * 2.2):
                problems.append(f'LONG {uid}: {len(src)} -> {len(dst)}')
    extra = set(out) - {u['id'] for p in batch for u in p['units']}
    if extra:
        problems.append(f'EXTRA ids: {sorted(extra)[:10]}')
    return problems

if __name__ == '__main__':
    probs = validate(sys.argv[1], sys.argv[2])
    print('\n'.join(probs) if probs else 'OK')
    print(f'-- {len(probs)} problems', file=sys.stderr)
