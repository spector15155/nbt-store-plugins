"""Build the QNX plugin and its RHMI resources using the Store packer."""
import io
import os
from pathlib import Path
import subprocess
import sys
import xml.etree.ElementTree as ET
import zipfile

from PIL import Image, ImageDraw

ROOT = Path(__file__).resolve().parent
sys.path.insert(0, str(ROOT.parent / "tools"))
import pack
import design
import strings_vm
import json
import hashlib

NAME = "NpmVehicleMonitor"
DOC = dict(id="vehicle-monitor", name="Vehicle Data", version="0.2.0",
           kind="pluginapp", packageId=NAME)
PAGES = strings_vm.TABS


def archive(entries):
    data = io.BytesIO()
    with zipfile.ZipFile(data, "w") as out:
        for name, value in entries.items():
            out.writestr(zipfile.ZipInfo(name), value, zipfile.ZIP_DEFLATED)
    return data.getvalue()


def images():
    entries = {}

    def add(idx, im):
        stream = io.BytesIO()
        im.save(stream, "PNG")
        entries[f"{idx}.png"] = stream.getvalue()

    icon = Image.new("RGBA", (90, 90))
    pen = ImageDraw.Draw(icon)
    pen.arc((8, 10, 82, 84), 145, 395, "#dce4ec", 6)
    pen.arc((8, 10, 82, 84), 301, 354, "#fa782c", 6)
    pen.line((45, 47, 65, 27), "#fa782c", 5)
    pen.ellipse((39, 41, 51, 53), "#ffffff")
    add(57000, icon)
    add(57001, Image.new("RGBA", (120, 120)))
    add(57002, Image.new("RGBA", (710, 40)))
    for i in range(4):
        add(57010+i, design.face(i))
    for i in range(51):
        add(57100+i, design.dial(i))
        add(57200+i, design.dial(i, True))
        add(57300+i, design.strip(i))
    add(57151, design.dial(-1))
    add(57351, design.strip(-1))
    return archive(entries)


def layout():
    root = ET.Element("pluginApps")
    app = ET.SubElement(root, "pluginApp", applicationType="VehicleInformation",
                        applicationWeight="191", text=DOC["name"])
    entry = ET.SubElement(app, "entryButton", action="5", id="1", model="3", imageModel="4", previewModel="13")
    ET.SubElement(ET.SubElement(entry, "properties"), "property", id="23", value="2")
    actions = ET.SubElement(app, "actions")
    ET.SubElement(actions, "hmiAction", id="5", target="10")
    models = ET.SubElement(app, "models")
    ET.SubElement(models, "textIdModel", id="3", textId="1")
    ET.SubElement(models, "imageIdModel", id="4", imageId="57000")
    ET.SubElement(models, "raPreviewModel", id="13", modelType="StatePreview", previewState="10")
    state = ET.SubElement(ET.SubElement(app, "hmiStates"), "hmiState", id="10", textModel="3", text=DOC["name"])
    body = ET.SubElement(state, "components")

    def place(tag, idx, x, y, w, h, **attrs):
        item = ET.SubElement(body, tag, id=str(idx), **attrs)
        props = ET.SubElement(item, "properties")
        for key, value in [(20, x), (21, y), (9, w), (10, h)]:
            ET.SubElement(props, "property", id=str(key), value=str(value))

        if tag == "image":
            ET.SubElement(props, "property", id="2", value="false")
            ET.SubElement(props, "property", id="3", value="true")

    ET.SubElement(models, "imageIdModel", id="70", imageId="57010")
    place("image", 370, 18, 68, 1164, 308, model="70")
    ET.SubElement(models, "imageIdModel", id="71", imageId="57002")
    place("image", 371, 432, 299, 710, 40, model="71")
    for i, title in enumerate(PAGES):
        ET.SubElement(actions, "raAction", id=str(100+i))
        ET.SubElement(models, "textIdModel", id=str(20+i), textId=str(2+i))
        place("button", 200+i, 18+291*i, 6, 285, 58, action=str(100+i),
              text=title, model=str(20+i))
    for i in range(6):
        x, y = 18+388*(i % 3), 68+154*(i // 3)
        ET.SubElement(models, "raDataModel", id=str(40+i))
        ET.SubElement(models, "textIdModel", id=str(30+i), textId=str(10+i))
        ET.SubElement(models, "textIdModel", id=str(80+i), textId=str(40+i))
        place("label", 330+i, x+146, y+21, 239, 48, model=str(30+i))
        place("label", 340+i, x+146, y+70, 111, 58, model=str(40+i))
        place("label", 380+i, x+259, y+70, 127, 58, model=str(80+i))
        ET.SubElement(models, "imageIdModel", id=str(50+i), imageId="57151")
        place("image", 350+i, x+13, y+18, 120, 120, model=str(50+i))
    ET.SubElement(models, "textIdModel", id="60", textId="6")
    place("label", 360, 44, 380, 1100, 48, model="60")
    for i, x in enumerate((430, 946)):
        ET.SubElement(models, "textIdModel", id=str(90+i), textId="6")
        place("label", 390+i, x, 239, 230, 48, model=str(90+i))
    ET.indent(root)
    return ET.tostring(root, encoding="utf-8", xml_declaration=True)


def build():
    dest = ROOT.parent / "dist" / DOC["id"]
    dest.mkdir(parents=True, exist_ok=True)
    lib = dest / f"lib{NAME}.so"
    sdk = Path(os.environ.get("QNX_SDK", "C:/QNX650"))
    host = sdk / "host/win32/x86"
    env = dict(os.environ, QNX_HOST=host.as_posix(), QNX_TARGET=(sdk/"target/qnx6").as_posix(),
               PATH=str(host/"usr/bin")+os.pathsep+os.environ["PATH"])
    subprocess.run([host/"usr/bin/qcc.exe", "-Vgcc_ntoarmv7le_gpp", "-O2", "-Wall",
                    "-D_QNX_SOURCE", "-march=armv7-a", "-mfpu=vfpv3", "-mfloat-abi=softfp",
                    "-fPIC", "-shared", "-Wl,-soname,"+lib.name, "-Wl,--allow-shlib-undefined",
                    "-o", lib, "monitor.cpp", "-lsocket", "-lang-c++"], cwd=ROOT, env=env, check=True)
    files = {lib.name: lib.read_bytes(), NAME+".xml": layout(),
             NAME+".manifest": (ROOT/"NpmVehicleMonitor.manifest").read_bytes(),
             NAME+"_ALL_Texts.zip": archive(strings_vm.resources()),
             NAME+"_ALL_Images.zip": images()}
    package = dest / f"{pack.package_id(DOC)}-{DOC['version']}.nbtpkg"
    package.write_bytes(pack.nbtpkg_bytes(DOC, files))
    tag = DOC["id"]+"/v"+DOC["version"]
    entry = dict(id=pack.package_id(DOC), huId=NAME, name=DOC["name"], version=DOC["version"],
                 summary="Live engine data, temperatures, estimated longitudinal G and vehicle readings.",
                 tag=tag, size=package.stat().st_size,
                 url=pack.asset_url("spector15155/nbt-store-plugins", tag, package.name),
                 sha256=hashlib.sha256(package.read_bytes()).hexdigest())
    (dest/"index.json").write_text(json.dumps({"format":1,"packages":[entry]}, indent=2)+"\n", encoding="utf-8")
    print(package)


if __name__ == "__main__":
    build()
