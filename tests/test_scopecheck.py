"""Run the same black-box CLI checks on a built ScopeCheck executable."""

import os
from pathlib import Path
import subprocess
import sys
import tempfile


def run_case(executable, name, before, after, rules, expected_code,
             expected_lines=(), error=None, request=None, unreadable=False):
    with tempfile.TemporaryDirectory(prefix="scopecheck ") as temp:
        root = Path(temp)
        folders = (root / "before", root / "after")
        for folder, files in zip(folders, (before, after)):
            if files is None:
                continue
            folder.mkdir()
            for relative, contents in files.items():
                path = folder / relative
                path.parent.mkdir(parents=True, exist_ok=True)
                path.write_bytes(contents.encode("utf-8"))
        if unreadable:
            (folders[1] / "math.cpp").chmod(0)
        allowlist = root / "allowed.txt"
        allowlist.write_bytes(rules.encode("utf-8"))
        command = [str(executable), *map(str, folders), str(allowlist)]
        if request is not None:
            request_path = root / "request.txt"
            request_path.write_text(request, encoding="utf-8")
            command += ["--review", str(request_path)]
        result = subprocess.run(command, capture_output=True, encoding="utf-8",
                                errors="replace", timeout=15)
        assert result.returncode == expected_code, (name, result)
        if error is not None:
            assert not result.stdout and error in result.stderr, (name, result)
        else:
            lines = result.stdout.splitlines()
            assert not result.stderr, (name, result)
            if request is not None:
                assert lines[0] == "# ScopeCheck review request", (name, result)
                assert any(request.strip() in line for line in lines), (name, result)
                assert all(any(line.lstrip().startswith(prefix) for line in lines)
                           for prefix in expected_lines), (name, result)
            else:
                assert len(lines) == len(expected_lines), (name, result)
                assert all(line.startswith(prefix) for line, prefix in zip(lines, expected_lines)), (name, result)
        print(f"PASS {name} (exit {expected_code})")


def check_example(exe, folder, scope, code):
    # Use the actual files shipped with the project, without modifying them.
    root = Path(__file__).resolve().parents[1] / "examples"
    command = [str(exe), str(root / "before"), str(root / folder),
               str(root / "allowed.txt"), "--review", str(root / "request.txt")]
    result = subprocess.run(command, capture_output=True, encoding="utf-8",
                            errors="replace", timeout=15)
    request = "Fix only the add function in calculator.cpp."
    assert result.returncode == code and not result.stderr, result
    assert result.stdout.startswith("# ScopeCheck review request"), result
    assert request in result.stdout, result
    assert f"MODIFIED\t{scope}\tcalculator.cpp\t" in result.stdout, result
    print(f"PASS examples/{folder}: {scope} (exit {code})")


def main():
    if not __debug__:
        sys.exit("Run Python without -O so that checks are enabled.")
    if len(sys.argv) != 2:
        sys.exit("Usage: python tests/test_scopecheck.py <path-to-ScopeCheck>")
    exe = Path(sys.argv[1]).resolve()
    if not exe.is_file():
        sys.exit("Executable not found. Build ScopeCheck and check the supplied path.")
    original = 'int add(int x) { return x + 1; }\nint other() { return 1; }\n'
    inner = 'int add(int x) {\n  // } in a comment\n  const char* s = "}";\n  return x + 2;\n}\nint other() { return 1; }\n'
    old = {"math.cpp": original}
    edit = {"math.cpp": inner}
    rule = "math.cpp#add\n"
    run_case(exe, "no changes", old, old, rule, 0, ("NO_CHANGES",))
    run_case(exe, "whole-file rule and mixed additions/deletions",
             {**old, "old.h": ""}, {**edit, "new.h": ""}, "math.cpp\nnew.h\n", 1,
             ("MODIFIED\tIN_SCOPE\tmath.cpp", "DELETED\tOUT_OF_SCOPE\told.h",
              "ADDED\tIN_SCOPE\tnew.h"))
    run_case(exe, "reverse addition/deletion permission", {"old.h": ""}, {"new.h": ""},
             "old.h\n", 1, ("DELETED\tIN_SCOPE\told.h", "ADDED\tOUT_OF_SCOPE\tnew.h"))
    run_case(exe, "only authorized body changed; comments, strings and shifted lines",
             old, edit, rule, 0, ("MODIFIED\tIN_SCOPE\tmath.cpp\tadd (after line 1)",))
    run_case(exe, "another function also changed",
             old, {"math.cpp": inner.replace("return 1;", "return 9;")}, rule, 1,
             ("MODIFIED\tOUT_OF_SCOPE\tmath.cpp",))
    run_case(exe, "insertion outside body moves line numbers",
             old, {"math.cpp": "#include <cstdio>\n" + inner}, rule, 1,
             ("MODIFIED\tOUT_OF_SCOPE\tmath.cpp",))
    run_case(exe, "signature changed", old, {"math.cpp": inner.replace("int add", "long add")},
             rule, 1, ("MODIFIED\tOUT_OF_SCOPE\tmath.cpp",))
    run_case(exe, "nested rules, BOM and CRLF", {"src/math.cpp": original}, {"src/math.cpp": inner},
             "\ufeffsrc\\math.cpp#add\r\n", 0, ("MODIFIED\tIN_SCOPE\tsrc/math.cpp",))
    run_case(exe, "two selected bodies", old, {"math.cpp": inner.replace("return 1;", "return 9;")},
             rule + "math.cpp#other\n", 0, ("MODIFIED\tIN_SCOPE\tmath.cpp",))
    run_case(exe, "removed file with function-only permission", old, {}, rule, 1,
             ("DELETED\tOUT_OF_SCOPE\tmath.cpp",))
    run_case(exe, "macro marks analysis unknown", old, {"math.cpp": "#define BIAS 2\n" + inner},
             rule, 3, ("MODIFIED\tUNANALYZED\tmath.cpp",))
    run_case(exe, "overloaded name marks analysis unknown", old,
             {"math.cpp": inner + "double add(double x) { return x; }\n"}, rule, 3,
             ("MODIFIED\tUNANALYZED\tmath.cpp",))
    run_case(exe, "missing function marks analysis unknown", old,
             {"math.cpp": inner.replace("int add(", "int plus(")}, rule, 3,
             ("MODIFIED\tUNANALYZED\tmath.cpp",))
    run_case(exe, "conflicting modes are rejected", old, edit, rule + "math.cpp\n", 2,
             error="Invalid rule")
    run_case(exe, "missing input directory", old, None, rule, 2, error="Not an existing directory")
    check_permissions = os.name == "posix" and os.geteuid() != 0
    if check_permissions:
        run_case(exe, "unreadable file aborts without partial output",
                 {"aaa.h": "", **old}, edit, rule, 2, error="Could not open:", unreadable=True)
    run_case(exe, "review export preserves the deterministic status and request", old,
             {"math.cpp": inner.replace("return 1;", "return 9;")}, rule, 1,
             ("MODIFIED\tOUT_OF_SCOPE\tmath.cpp",), request="Change add without changing other.\n")

    check_example(exe, "after", "OUT_OF_SCOPE", 1)
    check_example(exe, "corrected", "IN_SCOPE", 0)
    if not check_permissions:
        print("SKIP unreadable file (requires a non-root POSIX user)")
    print("All applicable tests passed.")


if __name__ == "__main__":
    main()
