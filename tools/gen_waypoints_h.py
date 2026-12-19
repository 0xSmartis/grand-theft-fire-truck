"""Generate the Waypoint.h based on a .glb empties"""
"""python3 tools/gen_waypoints_h.py assets/ground.glb src/waypoints.h"""

import json, struct, sys

data = open(sys.argv[1], "rb").read()
json_size = struct.unpack_from("<I", data, 12)[0]
nodes = json.loads(data[20:20 + json_size])["nodes"]
points = sorted((n["name"], n.get("translation", [0, 0, 0]))
                for n in nodes if n.get("name", "").startswith("Waypoint"))
if len(points) < 2:
    sys.exit(f"{sys.argv[1]}: need at least 2 'Waypoint' empties. Found: {len(points)}")

with open(sys.argv[2], "w") as out:
    out.write(f"// Auto-Generated from {sys.argv[1]}. U Can't Touch This.\n#pragma once\n\n")
    out.write(f"#define WAYPOINT_COUNT {len(points)}\n\n")
    out.write("static const struct { float x, z; } waypoints[WAYPOINT_COUNT] = {\n")
    for name, (x, _, z) in points:
        out.write(f"    {{{x:.3f}f, {z:.3f}f}},  // {name}\n")
    out.write("};\n")