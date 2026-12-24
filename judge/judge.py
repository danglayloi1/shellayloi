#!/usr/bin/env python3
import pathlib
import subprocess
import sys

folder = sys.argv[1]
shell = './build/shellayloi'

files = sorted(pathlib.Path(folder).glob("*.in"))

num_files = len(files)
num_passed = 0

if num_files == 0:
    print(f"no tests found in {folder}")
    sys.exit(1)

for i, file in enumerate(files, 1):
    data = file.read_bytes()

    try:
        result = subprocess.run([shell], input=data, stdout=subprocess.PIPE, stderr=subprocess.DEVNULL, timeout=5)
    except subprocess.TimeoutExpired:
        print(f"TEST {i}/{num_files} {file.stem}: FAIL! (timeout)")
        continue

    expected = subprocess.run(["bash"], input=data, stdout=subprocess.PIPE, stderr=subprocess.DEVNULL, timeout=5)

    print(f"TEST {i}/{num_files} {file.stem}: ")

    if result.stdout == expected.stdout and result.returncode == expected.returncode:
        num_passed += 1
        print("PASS!")
    else:
        print("FAIL!")

    print("Expected output: ", expected.stdout)
    print("Expected returncode: ", expected.returncode)
    print("Result output: ", result.stdout)
    print("Result returncode: ", result.returncode)

print("")
print(f"{num_passed}/{num_files} passed")
sys.exit(num_passed != num_files)