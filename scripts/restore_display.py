"""Restore original display files using git via subprocess (bypasses broken bash)."""
import subprocess
import os
import sys

GIT = r'D:\Git\bin\git.exe'
REPO = r'D:\a_colleage\smatrkeyboard'

def git_show(filepath):
    """Get file content from HEAD using git show."""
    result = subprocess.run(
        [GIT, 'show', f'HEAD:{filepath}'],
        capture_output=True,
        cwd=REPO,
        text=False,  # binary mode
    )
    if result.returncode != 0:
        print(f"ERROR git show HEAD:{filepath}: {result.stderr.decode('utf-8', errors='replace')}")
        return None
    return result.stdout

def main():
    files = [
        'components/display/display_device.c',
        'components/display/CMakeLists.txt',
    ]

    for filepath in files:
        print(f"Restoring: {filepath}")
        content = git_show(filepath)
        if content is None:
            print(f"  FAILED")
            continue

        out_path = os.path.join(REPO, filepath)
        os.makedirs(os.path.dirname(out_path), exist_ok=True)
        with open(out_path, 'wb') as f:
            f.write(content)
        print(f"  OK ({len(content)} bytes) -> {out_path}")

    print("\nDone!")

if __name__ == '__main__':
    main()
