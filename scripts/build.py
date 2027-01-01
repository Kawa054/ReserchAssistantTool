"""Build the desktop GUI for WebGL 2 and a separate headless MCP module."""
from pathlib import Path
import json
import os
import shutil
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / "mcp" / "generated"
SITE = ROOT / ".odsat" / "site"
SDK = ROOT / ".odsat" / "emsdk"
# Only public examples from the original repository belong in the demo.
EXAMPLES = {
    "coupled": ("data3_fgffgf_origami2.json", 0.45, 1.2, True),
    "signed": ("data1_default_origami2.json", 0.15, -2.8, True),
    "asymmetric": ("data1_default_origami_asymmetry.json", 0.65, -0.6, False),
}


def write_presets():
    presets = {}
    for key, (file, d, rho, negative) in EXAMPLES.items():
        source = json.loads((ROOT / "dataset" / file).read_text(encoding="utf-8"))
        source["parameters"].setdefault("mu", 0)
        presets[key] = dict(parameters=source["parameters"], data=source["data"],
                            initial=dict(d=d, rho=rho), allowNegative=negative)
    (OUT / "presets.mjs").write_text("export default " + json.dumps(presets) + ";\n", encoding="utf-8")


def main():
    OUT.mkdir(parents=True, exist_ok=True)
    write_presets()
    env = os.environ.copy()
    if (SDK / ".emscripten").is_file():
        env["EM_CONFIG"] = str(SDK / ".emscripten")
        compiler = [sys.executable, str(SDK / "upstream/emscripten/em++.py")]
    else:
        compiler = [shutil.which("em++") or "em++"]
    includes = ["src/common", "src/dynamical_system", "src/gui/analysis_window_gui",
                "dependencies/glm", "dependencies/imgui"]
    sources = ["bindings/simulation.cpp", "src/common/OrigamiDataManager.cpp",
               "src/dynamical_system/DynamicalSystem.cpp", "src/dynamical_system/OrigamiMap.cpp",
               "src/dynamical_system/Maxwell.cpp", "src/dynamical_system/Spidron.cpp",
               "src/gui/analysis_window_gui/OrigamiModeler.cpp"]
    if "--web-only" not in sys.argv:
        subprocess.run([*compiler, *sources, *["-I" + d for d in includes],
                    "-std=c++17", "-O3", "-lembind", "--no-entry",
                    "-sENVIRONMENT=node", "-sMODULARIZE=1", "-sALLOW_MEMORY_GROWTH=1",
                    "-sFILESYSTEM=0", "-o", str(OUT / "odsat.mjs")],
                   cwd=ROOT, env=env, check=True)
    if "--mcp-only" in sys.argv:
        return
    SITE.mkdir(parents=True, exist_ok=True)
    includes += ["src", "src/gui/data_loader_window_gui", "src/gui/crease_pattern_maker_window_gui",
                 "dependencies/implot", "dependencies/nlohmann"]
    gui = sorted(str(p.relative_to(ROOT)) for p in (ROOT / "src").rglob("*.cpp"))
    gui += ["dependencies/imgui/" + name + ".cpp" for name in
            ("imgui", "imgui_draw", "imgui_widgets", "imgui_tables", "imgui_impl_glfw", "imgui_impl_opengl3")]
    gui += ["dependencies/implot/implot.cpp", "dependencies/implot/implot_items.cpp"]
    assets = ["--embed-file", "web/fonts/MPLUS1p-Regular.ttf@/font.ttf"]
    for key, (file, *_) in EXAMPLES.items():
        assets += ["--embed-file", f"dataset/{file}@/{key}.json"]
    subprocess.run([*compiler, *gui, *["-I" + d for d in includes], *assets,
                    "-std=c++17", "-O2", "-DNDEBUG", "-fexceptions", "-DIMGUI_IMPL_OPENGL_ES3",
                    "-DImDrawIdx=unsigned int", "-sUSE_GLFW=3", "-sMIN_WEBGL_VERSION=2", "-sMAX_WEBGL_VERSION=2",
                    "-sALLOW_MEMORY_GROWTH=1", "-sENVIRONMENT=web", "-o", str(SITE / "odsat.js")],
                   cwd=ROOT, env=env, check=True)
    html = (ROOT / "web/index.html").read_text(encoding="utf-8")
    (SITE / "index.html").write_text(html, encoding="utf-8")
    shutil.copyfile(ROOT / "web/fonts/OFL.txt", SITE / "OFL.txt")


if __name__ == "__main__":
    main()
