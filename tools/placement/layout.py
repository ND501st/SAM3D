"""Read the generated MapLayout and query its live ground, without copying terrain logic."""
import cmath
import math
import os
import subprocess
from dataclasses import dataclass
from library import ROOT


@dataclass
class Zone:
    name: str
    kind: str
    p: complex
    radius: float


@dataclass
class Host:
    part: str
    p: complex
    height: float
    length: float
    width: float
    top: float
    u: complex
    use: int = 0

    @property
    def key(self):
        return f"{self.part}/{round(self.p.real*100)}/{round(self.p.imag*100)}"


def adapter():
    directory = ROOT / "build/placement"
    directory.mkdir(exist_ok=True, parents=True)
    binary = directory / ("layout.exe" if os.name == "nt" else "layout")
    source = ROOT / "tools/placement/layout.cpp"
    headers = ROOT / "simcore/include"
    if not binary.is_file() or any(p.stat().st_mtime_ns > binary.stat().st_mtime_ns
                                   for p in [source, *headers.rglob("*.hpp")]):
        subprocess.run([os.environ.get("CXX", "c++"), "-std=c++17", "-O2", "-fno-exceptions", "-fno-rtti",
                        "-Wall", "-Wextra", "-Wshadow", "-Wconversion", "-Werror",
                        "-I"+str(headers), str(source), "-o", str(binary)], check=True)
    return binary


class Layout:
    def __init__(self, district, executable=None):
        self.district = district
        self.drives = []
        self.executable = executable
        self.zones, self.hosts, self.lines, self.bridges = [], [], [], []

    def __enter__(self):
        self.proc = subprocess.Popen([self.executable or adapter(), ROOT/"data", f"maps/{self.district}.json"],
                                     text=True, stdin=subprocess.PIPE, stdout=subprocess.PIPE)
        try:
            for line in self.proc.stdout:
                fields = line.split()
                if fields[0] == "ready":
                    self.hosts.sort(key=lambda h: h.key)
                    return self
                self.receive(*fields)
            raise RuntimeError(f"Could not read layout for {self.district}")
        except BaseException:
            self.proc.kill()
            self.proc.wait()
            raise

    def receive(self, record, name, *v):
        if record == "map":
            self.seed = int(v[0])
        elif record == "zone":
            x, y, r = map(float, v[1:])
            self.zones.append(Zone(name, v[0], complex(x, y), r))
        elif record == "box":
            x, y, z, w, d, h, bearing, use = map(float, v)
            self.hosts.append(Host(name, complex(x, y), z, w, d, h, cmath.rect(1, math.pi/2 - bearing), int(use)))
        elif record == "line":
            it = iter(map(float, v[2:]))
            self.lines.append((name, v[0], float(v[1]), list(zip(it, it, it))))
        elif record == "drive":
            x,y,e,n,width = map(float,v)
            self.drives.append((complex(x,y),complex(e,n),width))
        elif record == "bridge":
            x, y, half = map(float, v)
            self.bridges.append((name, complex(x, y), half))
        else:
            raise ValueError(record)

    def probe(self, rect, survey=False):
        self.proc.stdin.write(f"{rect.p.real} {rect.p.imag} {(-1 if survey else 1)*rect.w/2} {rect.d/2} {cmath.phase(rect.u)}\n")
        self.proc.stdin.flush()
        ans = self.proc.stdout.readline().split()
        if not ans:
            raise RuntimeError("Ground probe failed")
        return ans[0] if len(ans) == 1 else tuple(map(float, ans))

    def __exit__(self, typ, value, traceback):
        self.proc.stdin.close()
        self.proc.stdout.close()
        if self.proc.wait() and typ is None:
            raise RuntimeError("Layout adapter failed")
