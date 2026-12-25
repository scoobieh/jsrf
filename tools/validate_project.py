#!/usr/bin/env python3
"""Static delivery checks only. This is not a substitute for MSBuild/UWP validation."""
import json
from pathlib import Path
import struct
import xml.etree.ElementTree as ET

ROOT = Path(__file__).resolve().parents[1]
MSBUILD = "{http://schemas.microsoft.com/developer/msbuild/2003}"
MANIFEST = "{http://schemas.microsoft.com/appx/manifest/foundation/windows10}"
UAP = "{http://schemas.microsoft.com/appx/manifest/uap/windows10}"
EXPECTED_IMAGES = {
    "StoreLogo.png": (50, 50),
    "Square44x44Logo.png": (44, 44),
    "Square71x71Logo.png": (71, 71),
    "Square150x150Logo.png": (150, 150),
    "Wide310x150Logo.png": (310, 150),
    "SplashScreen.png": (620, 300),
}


def require(condition, message):
    if not condition:
        raise SystemExit("FAIL: " + message)


def main():
    project = ET.parse(ROOT / "JsrfUwp.vcxproj").getroot()
    manifest = ET.parse(ROOT / "Package.appxmanifest").getroot()
    lock = json.loads((ROOT / "upstream.lock.json").read_text(encoding="utf-8"))
    require(lock["original_game_files_included"] is False, "Game files must not be bundled")
    configurations = {item.attrib["Include"] for item in project.iter(MSBUILD + "ProjectConfiguration")}
    require(configurations == {"Debug|x64", "Release|x64"}, "Expected x64 Debug/Release configurations")
    referenced = 0
    for tag in ("ClCompile", "ClInclude", "Image", "AppxManifest", "None"):
        for item in project.iter(MSBUILD + tag):
            if "Include" not in item.attrib:
                continue  # ItemDefinitionGroup metadata, not a file reference.
            path = ROOT / item.attrib["Include"].replace("\\", "/")
            require(path.is_file(), f"Missing project reference: {path}")
            require(".upstream" not in path.parts and "jsrf-source" not in path.parts,
                    "Upstream XBE patch sources must not be linked into UWP")
            referenced += 1
    families = {item.attrib["Name"] for item in manifest.iter(MANIFEST + "TargetDeviceFamily")}
    require("Windows.Xbox" in families, "Manifest must target Windows.Xbox")
    application = manifest.find(f".//{MANIFEST}Applications/{MANIFEST}Application")
    require(application is not None and application.attrib["EntryPoint"] == "JsrfUwp.App", "Unexpected entry point")
    require(application.attrib["Executable"] == "$targetnametoken$.exe", "Unexpected executable token")
    visual = application.find(UAP + "VisualElements")
    require(visual is not None, "Missing visual elements")
    image_paths = [visual.attrib["Square150x150Logo"], visual.attrib["Square44x44Logo"],
                   visual.find(UAP + "DefaultTile").attrib["Wide310x150Logo"],
                   visual.find(UAP + "DefaultTile").attrib["Square71x71Logo"],
                   visual.find(UAP + "SplashScreen").attrib["Image"],
                   manifest.find(f".//{MANIFEST}Properties/{MANIFEST}Logo").text]
    for relative in image_paths:
        path = ROOT / relative.replace("\\", "/")
        require(path.is_file(), f"Missing manifest image: {relative}")
        data = path.read_bytes()
        require(data[:8] == b"\x89PNG\r\n\x1a\n", f"Not a PNG: {path}")
        dimensions = struct.unpack(">II", data[16:24])
        require(dimensions == EXPECTED_IMAGES[path.name], f"Wrong image dimensions: {path.name} {dimensions}")
    for path in (ROOT / "tools").glob("*.py"):
        compile(path.read_text(encoding="utf-8"), str(path), "exec")
    for path in (ROOT / "src").rglob("*"):
        if path.suffix in {".cpp", ".hpp", ".h"}:
            text = path.read_text(encoding="utf-8")
            require("xboxkrnl" not in text.lower(), f"Original kernel reference in host source: {path}")
            require("jsrf-source" not in text, f"External source dependency in host source: {path}")
    print(f"PASS: static project checks ({referenced} project references, {len(image_paths)} manifest images, Xbox target, x64-only project)")
    print("NOT RUN: MSBuild, UWP compilation, signing, deployment, or Xbox hardware tests")


if __name__ == "__main__":
    main()
