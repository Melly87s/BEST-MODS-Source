"""Generate an export table and x64 forwarding stubs from a System32 DLL."""

import argparse
import os
from pathlib import Path

import pefile


RESOLVE_THUNK = """
.text
.seh_proc resolve_and_forward
resolve_and_forward:
    subq $0x88, %rsp
    .seh_stackalloc 0x88
    .seh_endprologue
    movq %rcx, 0x20(%rsp)
    movq %rdx, 0x28(%rsp)
    movq %r8, 0x30(%rsp)
    movq %r9, 0x38(%rsp)
    movq %r11, 0x40(%rsp)
    movq %xmm0, 0x48(%rsp)
    movq %xmm1, 0x50(%rsp)
    movq %xmm2, 0x58(%rsp)
    movq %xmm3, 0x60(%rsp)
    movq %r10, %rcx
    callq resolve_winmm_export
    movq 0x20(%rsp), %rcx
    movq 0x28(%rsp), %rdx
    movq 0x30(%rsp), %r8
    movq 0x38(%rsp), %r9
    movq 0x40(%rsp), %r11
    movq 0x48(%rsp), %xmm0
    movq 0x50(%rsp), %xmm1
    movq 0x58(%rsp), %xmm2
    movq 0x60(%rsp), %xmm3
    movq %rax, (%r11)
    testq %rax, %rax
    jz .Lmissing
    addq $0x88, %rsp
    jmpq *(%r11)
.Lmissing:
    addq $0x88, %rsp
    retq
.seh_endproc
"""


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", type=Path)
    parser.add_argument("--module", choices=("winmm", "winhttp", "version", "wininet", "opengl32", "dxgi"), default="winmm")
    args = parser.parse_args()
    system_dll = Path(os.environ["SystemRoot"]) / "System32" / f"{args.module}.dll"
    with pefile.PE(str(system_dll), fast_load=True) as library:
        library.parse_data_directories(directories=[pefile.DIRECTORY_ENTRY["IMAGE_DIRECTORY_ENTRY_EXPORT"]])
        exports = library.DIRECTORY_ENTRY_EXPORT.symbols

    definitions = [f"LIBRARY {args.module}", "EXPORTS"]
    assembly = [RESOLVE_THUNK.replace("resolve_winmm_export", f"resolve_{args.module}_export")]
    for export in exports:
        ordinal = export.ordinal
        symbol = f"forward_{ordinal}"
        if export.name:
            name = export.name.decode("ascii")
            definitions.append(f"    {name}={symbol} @{ordinal}")
            assembly.append(f'.section .rdata,"dr"\n.Lname_{ordinal}:\n    .asciz "{name}"')
            argument = f"leaq .Lname_{ordinal}(%rip), %r10"
        else:
            definitions.append(f"    {symbol} @{ordinal} NONAME")
            argument = f"movl ${ordinal}, %r10d"
        assembly.append(f"""
.data
.p2align 3
.Lcache_{ordinal}:
    .quad 0
.text
.globl {symbol}
{symbol}:
    leaq .Lcache_{ordinal}(%rip), %r11
    cmpq $0, (%r11)
    je .Lresolve_{ordinal}
    jmpq *(%r11)
.Lresolve_{ordinal}:
    {argument}
    jmp resolve_and_forward
""")

    args.output.mkdir(parents=True, exist_ok=True)
    basename = {"winmm": "WinMM", "winhttp": "WinHTTP", "version": "Version",
                "wininet": "WinINet", "opengl32": "OpenGL32", "dxgi": "DXGI"}[args.module]
    (args.output / f"{basename}.def").write_text("\n".join(definitions) + "\n", encoding="ascii")
    (args.output / f"{basename}.s").write_text("\n".join(assembly), encoding="ascii")


if __name__ == "__main__":
    main()
