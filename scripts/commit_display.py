"""Commit display component changes using git via subprocess."""
import subprocess
import sys

GIT = r'D:\Git\bin\git.exe'
REPO = r'D:\a_colleage\smatrkeyboard'

def run_git(args):
    result = subprocess.run(
        [GIT] + args,
        capture_output=True,
        cwd=REPO,
        text=True,
    )
    if result.returncode != 0:
        print(f"ERR: git {' '.join(args)}")
        print(result.stderr)
        return None
    return result.stdout

def main():
    # 1. Show current status
    print("=== git status ===")
    out = run_git(['status', '--short'])
    if out:
        print(out)

    # 2. Stage display component files
    display_files = [
        'components/display/CMakeLists.txt',
        'components/display/display_device.c',
        'components/display/display_font.c',
        'components/display/include/display_device.h',
        'components/display/include/display_font.h',
    ]

    print("=== git add ===")
    for f in display_files:
        out = run_git(['add', f])
        if out is not None:
            print(f"  staged: {f}")

    # 3. Commit
    print("\n=== git commit ===")
    msg = "fix(display): restore original 16x24 font and 8x16 scaling driver"
    out = run_git(['commit', '-m', msg])
    if out:
        print(out)
    else:
        print("(commit may have failed or nothing to commit)")

    print("\nDone! Check git log --oneline -3 to verify.")

if __name__ == '__main__':
    main()
