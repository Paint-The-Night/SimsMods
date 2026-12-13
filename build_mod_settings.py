"""Build a larger Steam Options control from SimReMods/SimsModLoader d384f1e."""
import argparse
import hashlib
from pathlib import Path
import subprocess
import tempfile


BUTTON = r"""
static void AddModsButton(cTSWin *panel)
{
    if (!panel || Win::Child(panel, kModsHolderId))
        return;
    cTSWin *holder = NewWin(s_aHolderVtbl, FillHolderVtbl);
    if (!holder)
        return;
    Field<unsigned long>(holder, Win::kOffWinId) = kModsHolderId;
    const long width = Win::W(panel);
    const long height = Win::H(panel);
    const char *caption = "Mod Settings";
    const bool fullSize = width >= 840;
    const long available = fullSize ? 190 : 112;
    Win::SetArea(holder, width - available, 0, width, height);
    if (!Win::ChildAdd(panel, holder))
        return;

    // Use the game's OK/Cancel push-button style in the spare widescreen area.
    // At low resolutions only the strip below the last gameplay row is clear.
    cTSWin *button = fullSize ? NewPushButton(holder, caption)
                              : NewButton(holder, caption, Font::BySize(9), 1);
    if (!button)
        return;
    const long w = fullSize ? Win::W(button) : available;
    const long h = fullSize ? Win::H(button) : 15;
    const long x = width - w - (fullSize ? 32 : 4);
    const long y = fullSize ? (height - h) / 2 : height - h;
    Win::SetArea(holder, x, y, x + w, y + h);
    Win::SetArea(button, 0, 0, w, h);
    Win::SetToolTip(button, "Change settings for installed mods");
    Log("Mod Settings button %ld x %ld at %ld,%ld in %ld x %ld panel",
        w, h, x, y, width, height);
}

"""


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("loader", type=Path)
    parser.add_argument("--zig", default="zig")
    args = parser.parse_args()
    loader = args.loader.resolve()
    source = loader / "mods" / "mod_options" / "mod_options.cpp"
    code = source.read_text(encoding="utf-8")
    if hashlib.sha256(code.encode()).hexdigest() != "914a89020be35ce229794c7bcd34a5fa1f91da38300a86d3dad3da6fed9fea23":
        raise ValueError("Expected SimReMods/SimsModLoader commit d384f1e")
    start = code.index("// where the button goes in the panel")
    end = code.index("// cWinOptions::Init:", start)
    code = code[:start] + BUTTON + code[end:]
    code = code.replace("kPopupW = 440", "kPopupW = 556")
    code = code.replace("kValueW = 64", "kValueW = 180")
    code = code.replace('"Mod options"', '"Mod Settings"')
    output = Path(__file__).with_name("mod_options_steam.dll").resolve()
    with tempfile.TemporaryDirectory() as work:
        modified = Path(work) / "mod_settings.cpp"
        modified.write_text(code, encoding="utf-8")
        subprocess.run([
            args.zig, "c++", "-target", "x86-windows-gnu", "-std=c++17",
            "-O2", "-shared", "-fno-omit-frame-pointer", "-fno-exceptions", "-fno-rtti",
            "-I", str(loader / "include"), "-I", str(source.parent),
            str(modified), "-o", str(output),
        ], cwd=work, check=True)


if __name__ == "__main__":
    main()
