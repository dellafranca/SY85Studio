"""Compile the exact fader drawing expression against the overload set reported
by MSVC. This is a focused portable overload regression test, not a JUCE build.
"""
from pathlib import Path
import re
import subprocess
import tempfile
import os
import shlex
root=Path(__file__).resolve().parents[1]
source=(root/"Source/StudioLook.h").read_text()
matches=re.findall(r'g\.fillRect\(cap\.getX\(\).*?\);',source)
assert len(matches)==1,matches
expression=matches[0]
program="""
struct Graphics {
 void fillRect(float,float,float,float) const {}
 void fillRect(int,int,int,int) const {}
};
struct Cap {
 float getX() const {return 0.f;}
 float getCentreY() const {return 0.f;}
 float getWidth() const {return 36.f;}
};
int main(){
 Graphics g;
 Cap cap;
 %s
}
"""
compiler=shlex.split(os.environ.get("CXX","g++"))
with tempfile.TemporaryDirectory() as tmp:
 p=Path(tmp)/"regression.cpp"
 # Demonstrate that the originally reported expression fails for this overload set.
 p.write_text(program % "g.fillRect(cap.getX()+3,cap.getCentreY()-1,cap.getWidth()-6,2);")
 before=subprocess.run(compiler+["-std=c++20","-fsyntax-only",str(p)],capture_output=True,text=True)
 assert before.returncode!=0 and "ambiguous" in before.stderr.lower(),before.stderr
 print("Original expression: ambiguous overload reproduced")
 p.write_text(program % expression)
 subprocess.run(compiler+["-std=c++20","-fsyntax-only",str(p)],check=True)
 print("Exact corrected StudioLook.h expression: overload resolution passes")
