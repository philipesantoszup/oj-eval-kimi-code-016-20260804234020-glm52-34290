#!/usr/bin/env python3
import random
import subprocess
import os
import sys
from collections import defaultdict

def gen_test(n, max_key_len=10, key_space=50, val_range=100, find_ratio=0.4, ins_ratio=0.4):
    lines = [str(n)]
    for _ in range(n):
        r = random.random()
        key = ''.join(random.choices('abcdefghijklmnopqrstuvwxyz', k=random.randint(1, max_key_len)))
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
    
    proc = subprocess.run(['./code'], input=inp, capture_output=True, text=True, timeout=30)
    return proc.stdout

def main():
    random.seed(42)
    failed = 0
    for t in range(200):
        n = random.randint(1, 500)
        inp = gen_test(n)
        expected = ref_solve(inp)
        actual = run_test(inp)
        if actual != expected:
            failed += 1
            print(f"Test {t} FAILED (n={n})")
            # Save the test case
            with open(f'/tmp/fail_test_{t}.txt', 'w') as f:
                f.write(inp)
            with open(f'/tmp/fail_expected_{t}.txt', 'w') as f:
                f.write(expected)
            with open(f'/tmp/fail_actual_{t}.txt', 'w') as f:
                f.write(actual)
            
            # Find first difference
            exp_lines = expected.split('\n')
            act_lines = actual.split('\n')
            for j in range(min(len(exp_lines), len(act_lines))):
                if exp_lines[j] != act_lines[j]:
                    print(f"First diff at line {j}: expected='{exp_lines[j]}' got='{act_lines[j]}'")
                    # Find the corresponding command
                    cmds = inp.strip().split('\n')[1:]
                    finds = [c for c in cmds if c.startswith('find')]
                    if j < len(finds):
                        print(f"Corresponding find command: {finds[j]}")
                    break
            if failed >= 3:
                break
    
    if failed == 0:
        print("All tests passed!")

if __name__ == '__main__':
    main()
