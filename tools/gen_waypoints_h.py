"""Generate the Waypoint.h based on a .glb empties"""
"""python3 tools/gen_waypoints_h.py assets/city.glb build/waypoints.h"""

import json, math, struct, sys

data = open(sys.argv[1], "rb").read()
json_size = struct.unpack_from("<I", data, 12)[0]
nodes = json.loads(data[20:20 + json_size])["nodes"]

start = next((n.get("translation", [0, 0, 0])
              for n in nodes if n.get("name") == "Starting_Location"), None)

if start is None:
    sys.exit(f"{sys.argv[1]}: No Starting_Location. Dude, where's my firetruck?")

fires = sorted((n["name"], n.get("translation", [0, 0, 0]))
               for n in nodes if n.get("name", "").startswith("Fire_Spawnpoint"))

if not fires:
    sys.exit(f"{sys.argv[1]}: No Fire_Spawnpoints found.")

hydrant = next((n.get("translation", [0, 0, 0])
                for n in nodes if n.get("name") == "Firehydrant"), None)

if hydrant is None:
    sys.exit(f"{sys.argv[1]}: No Firehydrant found.")

points = sorted((n["name"], n.get("translation", [0, 0, 0]))
                for n in nodes if n.get("name", "").startswith("Waypoint"))

if len(points) < 2:
    sys.exit(f"{sys.argv[1]}: need at least 2 Waypoints. Found: {len(points)}")

def yaw(n):
    _, y, _, w = n.get("rotation", [0, 0, 0, 1])
    return 2 * math.atan2(y, w)

blocks = sorted((n["name"], n.get("translation", [0, 0, 0]), yaw(n))
                for n in nodes if n.get("name", "").startswith("Roadblock"))

if not blocks:
    sys.exit(f"{sys.argv[1]}: No Roadblocks found.")
with open(sys.argv[2], "w") as out:
    out.write(f"// Auto-Generated from {sys.argv[1]}. U Can't Touch This.\n#pragma once\n\n")
    out.write('#include "globals.h"\n\n')

    x, _, z = start
    out.write(f"#define CITY_START_X ({x:.6f}f * CITY_SCALE)\n")
    out.write(f"#define CITY_START_Z ({z:.6f}f * CITY_SCALE)\n\n")

    x, _, z = hydrant
    out.write(f"#define HYDRANT_X ({x:.6f}f * CITY_SCALE)\n")
    out.write(f"#define HYDRANT_Z ({z:.6f}f * CITY_SCALE)\n\n")

    out.write(f"#define WAYPOINT_COUNT {len(points)}\n\n")
    out.write("static const struct { float x, z; } waypoints[WAYPOINT_COUNT] = {\n")

    for name, (x, _, z) in points:
        out.write(f"    {{{x:.3f}f * CITY_SCALE, {z:.3f}f * CITY_SCALE}},  // {name}\n")

    out.write("};\n\n")

    out.write(f"#define ROADBLOCK_COUNT {len(blocks)}\n\n")
    out.write("static const struct { float x, z, yaw; } roadblocks[ROADBLOCK_COUNT] = {\n")

    for name, (x, _, z), angle in blocks:
        out.write(f"    {{{x:.3f}f * CITY_SCALE, {z:.3f}f * CITY_SCALE, {angle:.4f}f}},  // {name}\n")

    out.write("};\n")

    out.write(f"\n#define FIRE_SPAWN_COUNT {len(fires)}\n\n")
    out.write("static const struct { float x, y, z; } fire_spawns[FIRE_SPAWN_COUNT] = {\n")

    for name, (x, y, z) in fires:
        out.write(f"    {{{x:.3f}f * CITY_SCALE, {y:.3f}f * CITY_SCALE, {z:.3f}f * CITY_SCALE}},  // {name}\n")

    out.write("};\n")