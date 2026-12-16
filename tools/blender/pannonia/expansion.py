"""Building list in stable order. Original file IDs are kept across releases."""
from dataclasses import dataclass

@dataclass(frozen=True)
class Study:
    draw: object
    title: str
    place: str
    category: str
    part: str
    angle: int
    elevation: int

additions = []

def register(category):
    def building(title,place=None,part=None,angle=32,elevation=19):
        def attach(fn):
            additions.append(Study(fn,title,place,category,part,angle,elevation))
            return fn
        return attach
    return building
