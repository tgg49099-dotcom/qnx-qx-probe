"""Produce the source form of the ten a4 mutations in an output directory."""
import sys
from pathlib import Path

MUTATIONS = (
    "QX_READ_ACCESS", "QX_WRITE_ACCESS", "QX_REPLY_BOUND", "QX_UNKNOWN_TYPE",
    "QX_POSITIONED_EOF", "QX_UNKNOWN_CONTROL", "QX_POSITION_PRESERVED",
    "QX_COMBINE_ORDER", "QX_ZERO_READ", "QX_OCB_RELEASE",
)


def make_variants(output):
    output.mkdir(parents=True, exist_ok=True)
    reference = Path(__file__).with_name("reference.c").read_text(encoding="utf-8")
    for number, mutation in enumerate(MUTATIONS, 1):
        variant = reference.replace("#define QX_FAULT QX_GOOD", f"#define QX_FAULT {mutation}")
        # Express the two access mutations as missing gates in the source.
        # The write handler still validates the extended message type.
        if number in (1, 2):
            direction = "read" if number == 1 else "write"
            variant = variant.replace(f"iofunc_{direction}_verify(ctp, msg, ocb, NULL)", "EOK")
            variant = variant.replace(f"int status = EOK;", "(void)ocb;\n    int status = EOK;")
        (output / f"variant-{number:02}.c").write_bytes(variant.encode("utf-8"))  # bytes: same hash on every OS


if __name__ == "__main__":
    make_variants(Path(sys.argv[1]))
