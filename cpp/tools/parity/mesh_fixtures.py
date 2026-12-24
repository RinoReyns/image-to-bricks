"""Parity fixtures of the C++ GLB loader (`itb::mesh::load_mesh`, P3.1): small GLB files that the three golden models
do not cover, and what `image_to_bricks.mesh.loading.load_mesh` (trimesh) returns for them. The golden models have one
node without a transform, vertex colours and no texture; these files add the other cases the loader reads: the node
transform as a matrix, as translation / rotation / scale (exact values and decimal ones, which differ in float32 and in
float64), a mirror (trimesh reverses the winding), a parent and a child, a node that the scene does not reach, vertex
colours as RGB and RGBA, and a material with a PNG texture, texture coordinates and a base colour factor.

Each case is `cpp/tests/parity_data/mesh/<case>.glb` (written byte for byte by `_glb_bytes`: no random numbers, no
compressor: PNG data in stored blocks) and the case `<case>` of `cases.json` in the form of stage_encoding.py, with its
arrays in the blob files of the pack. make_stage_fixtures.py writes them, so `--check` finds stale ones (`.glb` is a
fixture suffix).

The mesh is a 6 x 5 grid of points with a height: every coordinate is a multiple of 1/8, so float32 holds it exactly.
"""

import json
import struct
import zlib
from collections.abc import Mapping, Sequence
from pathlib import Path
from typing import Any, NamedTuple

import numpy as np
from numpy.typing import NDArray
from parity.fixture_pack import FixturePackWriter
from parity.stage_encoding import FixtureEncoder
from trimesh import Trimesh
from trimesh.visual import ColorVisuals, TextureVisuals

from image_to_bricks.mesh.loading import load_mesh

MESH_FOLDER_NAME = "mesh"
GRID_COLUMNS = 6
GRID_ROWS = 5
TEXTURE_SIZE = 8
PNG_SIGNATURE = b"\x89PNG\r\n\x1a\n"
FLOAT32_COMPONENT = 5126
UINT16_COMPONENT = 5123
UINT8_COMPONENT = 5121
ALIGNMENT = 4  # GLB chunks and buffer views of float32 start at multiples of 4
GLB_MAGIC = b"glTF"
GLB_VERSION = 2
JSON_CHUNK = b"JSON"
BINARY_CHUNK = b"BIN\x00"

type Json = dict[str, Any]


class _Texture(NamedTuple):
    png: bytes
    uv: NDArray[np.float32]


class _Case(NamedTuple):
    nodes: Sequence[Json]
    scene_roots: Sequence[int] = (0,)
    colours: NDArray[np.uint8] | None = None  # (n, 3) or (n, 4), normalised COLOR_0
    materials: Sequence[Json] = ()  # when given, the primitive uses material 0
    texture: _Texture | None = None
    uv: NDArray[np.float32] | None = None


def _grid_mesh() -> tuple[NDArray[np.float32], NDArray[np.uint16]]:
    """Vertices (x, y, height) in float32 and the triangles of the grid."""
    vertices = np.array(
        [
            (column / 2.0, row * 0.375, ((column * 7 + row * 3) % 5) / 8.0)
            for row in range(GRID_ROWS)
            for column in range(GRID_COLUMNS)
        ],
        np.float32,
    )
    triangles = []
    for row in range(GRID_ROWS - 1):
        for column in range(GRID_COLUMNS - 1):
            first = row * GRID_COLUMNS + column
            below = first + GRID_COLUMNS
            triangles += [(first, first + 1, below), (first + 1, below + 1, below)]
    return vertices, np.array(triangles, np.uint16)


def _grid_colours(channels: int) -> NDArray[np.uint8]:
    """One colour per vertex, from integer arithmetic."""
    count = GRID_COLUMNS * GRID_ROWS
    return np.array(
        [[(index * 37 + 11 * channel) % 256 for channel in range(channels)] for index in range(count)], np.uint8
    )


def _grid_uv() -> NDArray[np.float32]:
    """Texture coordinates inside 0 .. 1 whose value in float32 is not exact (the flip of V is done in float32)."""
    return np.array(
        [
            (column / (GRID_COLUMNS - 1), row / (GRID_ROWS - 1))
            for row in range(GRID_ROWS)
            for column in range(GRID_COLUMNS)
        ],
        np.float32,
    )


def _png_chunk(kind: bytes, data: bytes) -> bytes:
    return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data))


def _texture_png() -> bytes:
    """An 8 x 8 RGB PNG; its data is deflated in stored blocks (level 0), which every zlib writes the same way."""
    rows = b"".join(
        b"\x00" + bytes(value for x in range(TEXTURE_SIZE) for value in (x * 32, y * 32, (x * y * 5) % 256))
        for y in range(TEXTURE_SIZE)
    )
    header = struct.pack(">IIBBBBB", TEXTURE_SIZE, TEXTURE_SIZE, 8, 2, 0, 0, 0)
    return (
        PNG_SIGNATURE
        + _png_chunk(b"IHDR", header)
        + _png_chunk(b"IDAT", zlib.compress(rows, 0))
        + _png_chunk(b"IEND", b"")
    )


def _padded(data: bytes) -> bytes:
    return data + b"\x00" * (-len(data) % ALIGNMENT)


class _BufferBuilder:
    """The binary chunk and the buffer views and accessors that describe it."""

    def __init__(self) -> None:
        self.data = b""
        self.buffer_views: list[Json] = []
        self.accessors: list[Json] = []

    def add_view(self, data: bytes) -> int:
        self.buffer_views.append({"buffer": 0, "byteOffset": len(self.data), "byteLength": len(data)})
        self.data += _padded(data)
        return len(self.buffer_views) - 1

    def add_accessor(self, data: bytes, **fields: object) -> int:
        self.accessors.append({"bufferView": self.add_view(data), **fields})
        return len(self.accessors) - 1


def _primitive(case: _Case, builder: _BufferBuilder) -> Json:
    vertices, triangles = _grid_mesh()
    attributes = {
        "POSITION": builder.add_accessor(
            vertices.astype("<f4").tobytes(), componentType=FLOAT32_COMPONENT, count=len(vertices), type="VEC3"
        )
    }
    if case.colours is not None:
        kind = {3: "VEC3", 4: "VEC4"}[case.colours.shape[1]]
        attributes["COLOR_0"] = builder.add_accessor(
            case.colours.tobytes(), componentType=UINT8_COMPONENT, normalized=True, count=len(vertices), type=kind
        )
    if case.uv is not None:
        attributes["TEXCOORD_0"] = builder.add_accessor(
            case.uv.astype("<f4").tobytes(), componentType=FLOAT32_COMPONENT, count=len(vertices), type="VEC2"
        )
    indices = builder.add_accessor(
        triangles.astype("<u2").tobytes(), componentType=UINT16_COMPONENT, count=triangles.size, type="SCALAR"
    )
    primitive: Json = {"attributes": attributes, "indices": indices}
    if case.materials:
        primitive["material"] = 0
    return primitive


def _glb_bytes(case: _Case) -> bytes:
    """The GLB file of a case: one JSON chunk and one binary chunk."""
    builder = _BufferBuilder()
    document: Json = {
        "asset": {"version": "2.0"},
        "scene": 0,
        "scenes": [{"nodes": list(case.scene_roots)}],
        "nodes": list(case.nodes),
        "meshes": [{"primitives": [_primitive(case, builder)]}],
    }
    if case.materials:
        document["materials"] = list(case.materials)
    if case.texture is not None:
        document["textures"] = [{"source": 0}]
        document["images"] = [{"bufferView": builder.add_view(case.texture.png), "mimeType": "image/png"}]
    document["accessors"] = builder.accessors
    document["bufferViews"] = builder.buffer_views
    document["buffers"] = [{"byteLength": len(builder.data)}]
    json_chunk = _padded(json.dumps(document, separators=(",", ":")).encode("utf-8")).replace(b"\x00", b" ")
    total = 12 + 8 + len(json_chunk) + 8 + len(builder.data)
    return (
        GLB_MAGIC
        + struct.pack("<II", GLB_VERSION, total)
        + struct.pack("<I", len(json_chunk))
        + JSON_CHUNK
        + json_chunk
        + struct.pack("<I", len(builder.data))
        + BINARY_CHUNK
        + builder.data
    )


# A Blender export puts this on the node: y-up to z-up, exact in float32 and in float64.
BLENDER_MATRIX = [1, 0, 0, 0, 0, 0, -1, 0, 0, 1, 0, 0, 0, 0, 0, 1]
EXACT_MATRIX = [2, 0, 0, 0, 0, 2, 0, 0, 0, 0, 2, 0, 0.5, -0.25, 1, 1]
TEXTURE_MATERIAL = {"pbrMetallicRoughness": {"baseColorFactor": [0.5, 1.0, 0.0, 0.2], "baseColorTexture": {"index": 0}}}


def _cases() -> dict[str, _Case]:
    texture = _Texture(_texture_png(), _grid_uv())
    return {
        "matrix_blender": _Case([{"mesh": 0, "matrix": BLENDER_MATRIX}]),
        "matrix_exact": _Case([{"mesh": 0, "matrix": EXACT_MATRIX}]),
        "trs_exact": _Case([{"mesh": 0, "translation": [0.5, -0.25, 2], "scale": [2, 0.5, 4]}]),
        "mirror_x": _Case([{"mesh": 0, "translation": [1, 0, 0], "scale": [-1, 1, 1]}]),
        "trs_decimal": _Case(
            [
                {
                    "mesh": 0,
                    "translation": [0.1, 0.2, 0.3],
                    "rotation": [0, 0, 0.70710678, 0.70710678],
                    "scale": [0.01] * 3,
                }
            ]
        ),
        "parent_child": _Case(
            [
                {"translation": [1.5, 0, 0], "rotation": [0.2, 0.4, 0.1, 0.8], "scale": [1, 2, 1], "children": [1]},
                {
                    "mesh": 0,
                    "translation": [0.3, 0.7, -0.2],
                    "rotation": [0, 0.38268343236509, 0, 0.92387953251128],
                    "scale": [0.5] * 3,
                },
            ]
        ),
        "node_outside_scene": _Case([{"mesh": 0}, {"mesh": 0, "translation": [5, 5, 5]}]),
        "colours_rgb": _Case([{"mesh": 0}], colours=_grid_colours(3)),
        "colours_rgba": _Case([{"mesh": 0}], colours=_grid_colours(4)),
        "texture": _Case(
            [{"mesh": 0}],
            colours=_grid_colours(4),
            materials=[TEXTURE_MATERIAL],
            texture=texture,
            uv=texture.uv,
        ),
        "texture_without_factor": _Case(
            [{"mesh": 0}],
            materials=[{"pbrMetallicRoughness": {"baseColorTexture": {"index": 0}}}],
            texture=texture,
            uv=texture.uv,
        ),
        "factor_without_texture": _Case(
            [{"mesh": 0}],
            materials=[{"pbrMetallicRoughness": {"baseColorFactor": [0.2, 0.4, 0.6, 1.0]}}],
            uv=texture.uv,
        ),
    }


def _material_record(mesh: Trimesh) -> Mapping[str, object] | None:
    """What the colour sampling reads from a texture visual; None for a mesh with another kind of visual."""
    visual = mesh.visual
    if not isinstance(visual, TextureVisuals):
        return None
    texture = getattr(visual.material, "baseColorTexture", None)
    return {
        "base_colour_factor": getattr(visual.material, "baseColorFactor", None),
        "base_colour_texture": None if texture is None else np.asarray(texture.convert("RGB"), np.uint8),
    }


def _output_of(mesh: Trimesh) -> dict[str, object]:
    """The result of load_mesh as the C++ test reads it; vertex colours only for a mesh coloured by its vertices."""
    visual = mesh.visual
    vertex_colours = None
    if isinstance(visual, ColorVisuals) and visual.kind == "vertex":
        vertex_colours = np.asarray(visual.vertex_colors, np.uint8)
    uv = visual.uv if isinstance(visual, TextureVisuals) else None
    return {
        "vertices": np.asarray(mesh.vertices, np.float64),
        "faces": np.asarray(mesh.faces, np.int64),
        "vertex_colours": vertex_colours,
        "texture_coordinates": None if uv is None else np.asarray(uv, np.float64),
        "material": _material_record(mesh),
    }


def _encode_by_name(encoder: FixtureEncoder, value_by_name: Mapping[str, object], array_path: str) -> dict[str, object]:
    """A JSON object of the encoded values; a nested mapping becomes a nested object (encode itself writes a dict as a
    list of pairs)."""
    return {
        name: _encode_by_name(encoder, value, f"{array_path}.{name}")
        if isinstance(value, Mapping)
        else encoder.encode(value, f"{array_path}.{name}")
        for name, value in value_by_name.items()
    }


def write_mesh_fixtures(parity_data_dir: Path) -> Path:
    """Write parity_data_dir/mesh/ (which must not exist yet); returns that folder."""
    folder = parity_data_dir / MESH_FOLDER_NAME
    folder.mkdir(parents=True)
    pack = FixturePackWriter(folder)
    for name, case in _cases().items():
        glb_path = folder / f"{name}.glb"
        glb_path.write_bytes(_glb_bytes(case))
        encoder = FixtureEncoder(pack, {})
        record = {
            "function": "image_to_bricks.mesh.loading.load_mesh",
            "inputs": {"glb_path": f"{name}.glb"},
            "inputs_after": {},
            "output": _encode_by_name(encoder, _output_of(load_mesh(str(glb_path))), f"{name}.output"),
        }
        encoder.write_stage(name, record)
    pack.finish()
    return folder
