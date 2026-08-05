#!/usr/bin/env python3
import random
import subprocess
import os
import sys
import time
from collections import defaultdict

def gen_test(n, max_key_len=64, key_space=10000, val_range=2000000000, find_ratio=0.3, ins_ratio=0.5):
    lines = [str(n)]
    for _ in range(n):
        r = random.random()
        key = ''.join(random.choices('abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789', k=random.randint(1, max_key_len)))
        if r < ins_ratio:
            val = random.randint(-val_range, val_range)
            lines.append(f"insert {key} {val}")
        elif r < ins_ratio + find_ratio:
            lines.append(f"find {key}")
        else:
            val = random.randint(-val_range, val_range)
            lines.append(f"delete {key} {val}")
    return '\n'.join(lines) + '\n'

def ref_solve(inp):
    data = defaultdict(set)
    out = []
    has_find = False
    for line in inp.strip().split('\n')[1:]:
        parts = line.split()
        cmd = parts[0]
        if cmd == 'insert':
            key = parts[1]
            val = int(parts[2])
            data[key].add(val)
        elif cmd == 'delete':
            key = parts[1]
            val = int(parts[2])
            data[key].discard(val)
        elif cmd == 'find':
            has_find = True
            key = parts[1]
            if key in data and data[key]:
                out.append(' '.join(str(v) for v in sorted(data[key])))
            else:
                out.append('null')
    if not has_find:
        return ''
    return '\n'.join(out) + '\n'

def run_test(inp):
    data_file = "bpt_data"
    if os.path.exists(data_file):
        os.remove(data_file)
    proc = subprocess.run(['./code'], input=inp, capture_output=True, text=True, timeout=60)
    return proc.stdout

def main():
    random.seed(123)
    failed = 0
    for t in range(50):
        n = random.randint(1000, 5000)
        inp = gen_test(n)
        expected = ref_solve(inp)
        actual = run_test(inp)
        if actual != expected:
            failed += 1
            print(f"Test {t} FAILED (n={n})")
            if failed <= 2:
                with open(f'/tmp/stress_fail_{t}.txt', 'w') as f:
                    f.write(inp)
                with open(f'/tmp/stress_expected_{t}.txt', 'w') as f:
                    f.write(expected)
                with open(f'/tmp/stress_actual_{t}.txt', 'w') as f:
                    f.write(actual)
                exp_lines = expected.split('\n')
                act_lines = actual.split('\n')
                for j in range(min(len(exp_lines), len(act_lines))):
                    if exp_lines[j] != act_lines[j]:
                        print(f"  First diff at line {j}: expected='{exp_lines[j][:50]}' got='{act_lines[j][:50]}'")
                        break
            if failed >= 5:
                break
    
    if failed == 0:
        print("All stress tests passed!")

if __name__ == '__main__':
    main()
