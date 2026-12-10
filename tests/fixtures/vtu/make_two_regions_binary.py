"""Writes two-regions-binary.vtu, the binary golden file (D-114).

The file is built here from the layout in PROJECT.md (D-108, D-114), not by
the writer under test, so the writer is checked against an independent
description of the format. It holds the same mesh and fields as the ASCII
golden file two-regions.vtu. Run it from this directory:

    python3 make_two_regions_binary.py

Only the standard library is used. Every number is little-endian; each block
of the raw appended data is a UInt64 byte count followed by the array's bytes.
"""

import struct

REGION_NAMES = ["copper", "air"]
POTENTIAL = [0.0, 0.5, -1.25, 1e-3, 0.1]
REGION = [0, 1]
CURRENT_DENSITY = [1.0, 0.0, -2.5e6, 0.0, 3e-7, 4.0]
CONDUCTIVITY = [5.8e7, 0.0]
POINTS = [0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0, 1, 1, 1, 1]
CONNECTIVITY = [0, 1, 2, 3, 1, 2, 3, 4]
OFFSETS = [4, 8]
TYPES = [10, 10]  # VTK's tetrahedron


def packed(code, values):
    return struct.pack("<%d%s" % (len(values), code), *values)


# (indentation, element, attributes before format, the array's bytes), in file order.
ARRAYS = [
    (6, "Array", 'type="String" Name="region_names" NumberOfTuples="2"',
     b"".join(name.encode("utf-8") + b"\0" for name in REGION_NAMES)),
    (8, "DataArray", 'type="Float64" Name="potential" NumberOfComponents="1"',
     packed("d", POTENTIAL)),
    (8, "DataArray", 'type="UInt32" Name="region"', packed("I", REGION)),
    (8, "DataArray", 'type="Float64" Name="current_density" NumberOfComponents="3"',
     packed("d", CURRENT_DENSITY)),
    (8, "DataArray", 'type="Float64" Name="conductivity" NumberOfComponents="1"',
     packed("d", CONDUCTIVITY)),
    (8, "DataArray", 'type="Float64" NumberOfComponents="3"', packed("d", POINTS)),
    (8, "DataArray", 'type="Int64" Name="connectivity"', packed("q", CONNECTIVITY)),
    (8, "DataArray", 'type="Int64" Name="offsets"', packed("q", OFFSETS)),
    (8, "DataArray", 'type="UInt8" Name="types"', packed("B", TYPES)),
]

elements = []
blocks = b""
for indent, element, attributes, content in ARRAYS:
    elements.append('%s<%s %s format="appended" offset="%d"/>\n'
                    % (" " * indent, element, attributes, len(blocks)))
    blocks += struct.pack("<Q", len(content)) + content

region_names, potential, region, current, conductivity, points, *cells = elements
text = (
    '<?xml version="1.0"?>\n'
    '<VTKFile type="UnstructuredGrid" version="1.0" byte_order="LittleEndian" '
    'header_type="UInt64">\n'
    "  <UnstructuredGrid>\n"
    "    <FieldData>\n" + region_names + "    </FieldData>\n"
    '    <Piece NumberOfPoints="5" NumberOfCells="2">\n'
    "      <PointData>\n" + potential + "      </PointData>\n"
    "      <CellData>\n" + region + current + conductivity + "      </CellData>\n"
    "      <Points>\n" + points + "      </Points>\n"
    "      <Cells>\n" + "".join(cells) + "      </Cells>\n"
    "    </Piece>\n"
    "  </UnstructuredGrid>\n"
    '  <AppendedData encoding="raw">\n'
    "   _"
)

with open("two-regions-binary.vtu", "wb") as out:
    out.write(text.encode("ascii") + blocks + b"\n  </AppendedData>\n</VTKFile>\n")
