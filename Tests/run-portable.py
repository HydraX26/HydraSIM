"""Build and exercise the portable C++20 engine. Python is only a report driver."""
import csv
import datetime as dt
import html
import json
import os
from pathlib import Path
import platform
import subprocess
import sys
import tempfile
import time

root = Path(__file__).resolve().parents[1]
stamp = dt.datetime.now(dt.timezone.utc).strftime("%Y%m%dT%H%M%S%fZ")
out = root / "TestResults" / stamp
out.mkdir(parents=True)
results = []
compiler = os.environ.get("CXX", "g++")
def save():
    (out / "results.json").write_text(json.dumps(results, indent=2), encoding="utf-8")
    rows = []
    for r in results:
        checks = "".join(f"<tr><td>{html.escape(c['Group'])}</td><td>{html.escape(c['Check'])}</td><td>{c['Passed']} / {c['Failed']}</td><td>{html.escape(c['File'])} · {c['Line']}</td></tr>" for c in r["checks"])
        rows.append(f"<details><summary><b>{r['status']}</b> {html.escape(r['name'])} · {r['seconds']:.3f} s</summary><p>{html.escape(r['command'])}</p><pre>{html.escape(r['output'])}</pre><table>{('<tr><th>Group</th><th>Assertion</th><th>Passed / failed samples</th><th>Source</th></tr>'+checks) if checks else ''}</table></details>")
    passed=sum(r["status"]=="PASS" for r in results)
    checks={(c["File"],c["Line"],c["Check"]) for r in results for c in r["checks"]}
    total=sum(r["seconds"] for r in results)
    head="""<!doctype html><html lang="en"><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1"><title>HydraSIM · Portable test report</title>
<style>*{box-sizing:border-box}body{max-width:1100px;margin:0 auto;padding:32px clamp(16px,4vw,48px);font:15px/1.5 system-ui;color:#233746;background:#fbfcfd}header{border-top:5px solid #087e8b;padding:26px 0 15px}h1{font-size:clamp(28px,4vw,46px);margin:0;letter-spacing:-.04em}header small{color:#356b91;font-weight:650}section{display:flex;flex-wrap:wrap;gap:14px;margin:18px 0}article{min-width:145px;border:1px solid #c7d5de;border-radius:4px;padding:12px 17px;background:white}article strong{display:block;color:#23566e;font-size:26px}details{border-top:1px solid #bacbd3;padding:.7rem 0}summary{cursor:pointer}summary b{display:inline-block;min-width:50px;color:#245a47}pre,p{overflow-wrap:anywhere;white-space:pre-wrap}pre{background:#edf2f4;padding:12px}table{border-collapse:collapse;width:100%;font-size:13px}td,th{text-align:left;padding:.4rem;border-bottom:1px solid #dde4e8}th{background:#e8eff3}footer{margin-top:24px;color:#526778}</style>"""
    summary=f"<header><small>HydraSIM / Verification</small><h1>Portable test report</h1><p>{html.escape(stamp)} · {html.escape(platform.system())} {html.escape(platform.machine())}</p></header><section><article><strong>{passed} / {len(results)}</strong>Stages passed</article><article><strong>{len(checks)}</strong>Distinct assertion locations and labels</article><article><strong>{total:.1f} s</strong>Recorded stage time</article></section>"
    (out/"report.html").write_text(head+summary+"<p>Open a stage for its command, console output and assertion evidence. Repeated samples come from parameter matrices and numerical time steps.</p>"+"".join(rows)+"<footer>Windows desktop interaction and the MSVC build and deployment path require the Windows acceptance runner.</footer></html>",encoding="utf-8")

def run(name, args, folder, deps=True, missing_wire_control=False):
    start = time.monotonic()
    tsv = out / f"checks-{len(results):02}.tsv"
    status, output = "BLOCKED", "Prerequisite failed."
    cmd = [str(x) for x in args]
    if deps:
        try:
            p = subprocess.run(cmd, cwd=root, env={**os.environ,"TMPDIR":str(folder),"HYDRASIM_CHECK_REPORT":str(tsv)},stdout=subprocess.PIPE,stderr=subprocess.STDOUT,text=True,errors="replace",timeout=300)
            output=p.stdout
            if missing_wire_control:
                expected=(p.returncode==1 and "Observed Sum.Y = 7 (expected 14)" in output and "FAIL: Compiled ADD output equals 14" in output)
                output="Negative control. The ordinary verifier must reject the missing wire. Child exit "+str(p.returncode)+"\n"+output
            else:
                expected=p.returncode==0
            status="PASS" if expected else "FAIL"
        except (OSError,subprocess.TimeoutExpired) as e:
            status, output = "FAIL",str(e)
    with tsv.open(encoding="utf-8") if tsv.exists() else open(os.devnull) as f:
        checks=list(csv.DictReader(f, delimiter="\t"))
    display=[arg.replace(str(folder),"<temporary>").replace(str(root),"<solution>") for arg in cmd]
    output=output.replace(str(folder),"<temporary>").replace(str(root),"<solution>")
    results.append(dict(name=name,status=status,command=subprocess.list2cmdline(display),seconds=time.monotonic()-start,output=output,checks=checks))
    print(status,name,flush=True)
    save()
    return status=="PASS"

with tempfile.TemporaryDirectory() as temp:
    tmp=Path(temp)
    exe=tmp/"core"
    includes=["-I"+str(root/"Shared")]
    sources=[root/"Shared"/(n+".cpp") for n in ("Model","VisualModel","Engineering","Generate","Runtime","Trace","Coupling","ModbusServer","SimitLang","Script")]
    built=run("Build native test executable",[compiler,"-std=c++20","-O1","-pthread",*includes,root/"Tests/CoreTests.cpp",root/"Tests/CouplingTests.cpp",*sources,"-ldl","-o",exe],tmp)
    emit=run("Validate core and generate component plants",[exe,"--emit-library",tmp],tmp,built)
    blank=run("Generate empty plant",[exe,"--emit",tmp/"Empty.cpp"],tmp,built)
    for name in ("Empty","WiredSum","CrossChartSum","All","Signals","Hydraulics","ChemBasic","ThermalMixing","VirtualPLC","ControlsAndGraphics","PLCConnectors","PipeLines"):
        module=tmp/(name+".so")
        ok=run("Compile "+name,[compiler,"-std=c++20","-O1","-fPIC","-shared",*includes,tmp/(name+".cpp"),"-o",module],tmp,blank if name=="Empty" else emit)
        mode={"Empty":"--module","WiredSum":"--wired-sum","CrossChartSum":"--wired-sum","ControlsAndGraphics":"--palette-module","PLCConnectors":"--connector-module"}.get(name,"--library-module")
        run("Execute "+name,[exe,mode,module],tmp,ok)
        if name=="Signals":
            run("Runtime clock, pause, recovery and revision replacement",[exe,"--lifecycle-module",module],tmp,ok)
            run("SIMIT scripts",[exe,"--script-module",module],tmp,ok)
        if name in ("VirtualPLC","ThermalMixing"):
            run("Snapshot, trend and rollback · "+name,[exe,"--experiment-module",module],tmp,ok)
        if name=="VirtualPLC":
            run("Local PLC mapping and loopback TCP",[exe,"--coupling-module",module],tmp,ok)
    simit=tmp/"SimitDemo.so"
    ok=run("Compile SIMIT behaviour language plant",[compiler,"-std=c++20","-O1","-fPIC","-shared",*includes,tmp/"SimitDemo.cpp","-o",simit],tmp,emit)
    run("Execute SIMIT behaviour language plant",[exe,"--simit-module",simit],tmp,ok)
    override=tmp/"ProjectOverride.so"
    ok=run("Compile project-local component override",[compiler,"-std=c++20","-O1","-fPIC","-shared",*includes,tmp/"ProjectOverride"/"plant.cpp","-o",override],tmp,emit)
    run("Execute project-local component override",[exe,"--project-override",override],tmp,ok)
    broken=tmp/"MissingWire.so"
    ok=run("Compile deliberately disconnected ADD fixture",[compiler,"-std=c++20","-O1","-fPIC","-shared",*includes,tmp/"MissingWire.cpp","-o",broken],tmp,emit)
    run("Negative control: ordinary verifier rejects missing second wire",[exe,"--wired-sum",broken],tmp,ok,missing_wire_control=True)
print(out/"report.html")
sys.exit(int(any(r["status"]!="PASS" for r in results)))
