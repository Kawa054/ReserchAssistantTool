"""Package the native app and a file:// preview. Publish only .odsat/site."""
import base64
import html
import json
from zipfile import ZipFile, ZIP_DEFLATED

from build import EXAMPLES, OUT, ROOT, SITE

DIST = ROOT / "dist"
DEPS = ROOT / "dependencies"
WINDOWS = "ODSAT-Windows-x64.zip"


def notices():
    result = []
    for filename in ("imgui/LICENSE.txt", "implot/LICENSE", "glm/copying.txt", "GLFW/LICENSE.md"):
        result.append(filename + "\n" + (DEPS / filename).read_text(encoding="utf-8"))
    mit = result[1].split("Permission is hereby", 1)[1]
    for name, author in [("JSON for Modern C++", "2013-2025 Niels Lohmann"),
                         ("GLAD", "2013-2021 David Herberth"),
                         ("Emscripten", "2010-2014 Emscripten authors, see AUTHORS file.")]:
        result.append(f"{name}\nCopyright (c) {author}\n\nPermission is hereby{mit}")
    khr = (DEPS / "glad/include/KHR/khrplatform.h").read_text(encoding="utf-8")
    result.append(khr[khr.index("/*"):khr.index("*/")+2])
    return "\n\n".join(result)


def main():
    DIST.mkdir(exist_ok=True)
    SITE.mkdir(parents=True, exist_ok=True)
    licenses = notices()
    (SITE / "NOTICE.txt").write_text(licenses, encoding="utf-8")
    with ZipFile(SITE / WINDOWS, "w", compression=ZIP_DEFLATED) as archive:
        archive.write(ROOT / ".odsat/desktop/ReserchAssistTool.exe", "ODSAT.exe")
        archive.writestr("NOTICE.txt", licenses)
        for key, (name, *_) in EXAMPLES.items():
            design = json.loads((ROOT / "dataset" / name).read_text(encoding="utf-8"))
            design["parameters"].setdefault("mu", 0)
            archive.writestr(f"examples/{key}.json", json.dumps(design, indent=2))
    (DIST / WINDOWS).write_bytes((SITE / WINDOWS).read_bytes())
    # Keep the stdio tools separate from the Pages upload.
    with ZipFile(DIST / "ODSAT-MCP.zip", "w", compression=ZIP_DEFLATED) as archive:
        for name in ["package.json", "package-lock.json", "README.md", "mcp/server.mjs", "mcp/engine.mjs"]:
            archive.write(ROOT / name, name)
        for name in ["presets.mjs", "odsat.mjs", "odsat.wasm"]:
            archive.write(OUT / name, "mcp/generated/" + name)
        archive.writestr("NOTICE.txt", licenses)

    # file:// cannot fetch WebAssembly. Supply the same binary to Emscripten in memory.
    page = (SITE / "index.html").read_text(encoding="utf-8")
    wasm = base64.b64encode((SITE / "odsat.wasm").read_bytes()).decode()
    glue = (SITE / "odsat.js").read_text(encoding="utf-8")
    font_license = (SITE / "OFL.txt").read_text(encoding="utf-8")
    page = page.replace('<script src="./odsat.js" onerror="reportError()"></script>',
                        f'<script>Module.wasmBinary=Uint8Array.from(atob("{wasm}"),c=>c.charCodeAt(0));</script>\n'
                        f'<script>{glue}</script>\n'
                        f'<pre hidden>{html.escape(licenses + font_license)}</pre>')
    (DIST / "ODSAT.html").write_text(page, encoding="utf-8")
    with ZipFile(DIST / "ODSAT-Pages.zip", "w", compression=ZIP_DEFLATED) as archive:
        for name in ["index.html", "odsat.js", "odsat.wasm", "NOTICE.txt", "OFL.txt", WINDOWS]:
            archive.write(SITE / name, name)


if __name__ == "__main__":
    main()
