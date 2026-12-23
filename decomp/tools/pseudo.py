"""Ghidra's pseudocode of original functions, as a lead for writing source.

    python decomp/tools/pseudo.py 450130 450470        # about 20 seconds, prints and keeps it in build/ghidra/out

Uses the project copy in build/ghidra, and GHIDRA_DIR and JAVA_HOME from
private/paths.json. Pseudocode is not proof, and it must not be committed.
"""
import json
import os
import pathlib
import re
import subprocess
import sys

ROOT = pathlib.Path(__file__).resolve().parents[2]
HOME = ROOT / "build/ghidra"
SCRIPT = """import ghidra.app.script.GhidraScript;
import ghidra.app.decompiler.*;
import ghidra.program.model.listing.*;
import java.io.*;
public class Pseudo extends GhidraScript {
  public void run() throws Exception {
    DecompInterface d=new DecompInterface(); d.openProgram(currentProgram);
    String[] a=getScriptArgs();
    for(int k=1;k<a.length;k++){
      PrintWriter w=new PrintWriter(a[0]+"/"+a[k]+".c");
      Function f=currentProgram.getFunctionManager().getFunctionContaining(toAddr(a[k]));
      if(f==null)w.println("no function here");
      else{DecompileResults r=d.decompileFunction(f,120,monitor);
        w.println("// "+f.getEntryPoint()+(r.getDecompiledFunction()==null?" failed":"\\n"+r.getDecompiledFunction().getC()));}
      w.close();
    }
  }
}
"""


def main():
    """Prints the pseudocode of each address on the command line. Runs Ghidra only for those that are not kept yet."""
    paths = json.loads((ROOT / "private/paths.json").read_text())
    out = HOME / "out"
    out.mkdir(parents=True, exist_ok=True)
    (HOME / "scripts/Pseudo.java").write_text(SCRIPT)
    wanted = [f"{int(a, 16):08x}" for a in sys.argv[1:]]
    todo = [a for a in wanted if not (out / f"{a}.c").exists()]
    if todo:
        # Ghidra opens a project only for its owner, by name.
        owner = re.search(r'NAME="OWNER"[^>]*VALUE="([^"]+)"', (HOME / "GC471.rep/project.prp").read_text())[1]
        env = dict(os.environ, _JAVA_OPTIONS=f"-Duser.name={owner}", JAVA_HOME=paths["JAVA_HOME"], PATH=paths["JAVA_HOME"] + "/bin;" + os.environ["PATH"])
        done = subprocess.run([paths["GHIDRA_DIR"] + "/support/analyzeHeadless.bat", str(HOME), "GC471", "-process", "-noanalysis", "-readOnly",
                               "-scriptPath", str(HOME / "scripts"), "-postScript", "Pseudo.java", str(out), *todo],
                              env=env, stdin=subprocess.DEVNULL, capture_output=True, text=True, errors="replace", timeout=300)
        if not all((out / f"{a}.c").exists() for a in todo):
            raise SystemExit(done.stdout[-3000:] + done.stderr[-2000:])
    for a in wanted:
        print((out / f"{a}.c").read_text(errors="replace"))


if __name__ == "__main__":
    main()
