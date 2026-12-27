"""Adapt the project's restricted GLSL subset for the Clang/Wasm CPU renderer."""
import re
import sys
from pathlib import Path

source = Path(sys.argv[1]).read_text(encoding="utf-8")
# Keep the optical equations in one file. Clang checks the translated types.
shader = source[source.index("vec3 linearize("):]
shader = shader.replace("out vec3 ", "vec3 &").replace("out float ", "float &")
shader = shader.replace("void main()", "void shade(vec2 gl_FragCoord, vec4 &color)")
shader = re.sub(r'\b(i?vec[234])\(', r'make_\1(', shader)
shader = re.sub(r'(?<![\w.])(\d+\.\d*|\.\d+)(?![\w.])', r'\1f', shader)
Path(sys.argv[2]).write_text(shader, encoding="utf-8")
