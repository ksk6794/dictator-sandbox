"""What the headset's lenses hide, asked of SteamVR itself (docs/headset-performance.md, D2).

    python lens_mask.py <out.json>

Joins the running SteamVR as a background application (which starts nothing and draws nothing), asks IVRSystem for each
eye's hidden-area mesh, the triangles of the eye's picture, in 0..1 of its width and height, that no lens shows, and
writes their share of the picture with the triangles themselves. Exit code 2 when SteamVR is not there or gives no mesh.
"""
import json
import sys


def triangle_area(a, b, c):
    return abs((b[0] - a[0]) * (c[1] - a[1]) - (c[0] - a[0]) * (b[1] - a[1])) * 0.5


def main():
    out_file = sys.argv[1]
    import openvr

    try:
        system = openvr.init(openvr.VRApplication_Background)
    except openvr.OpenVRError as error:
        print("LENS MASK ERROR: SteamVR did not take a background application: %s %s" % (type(error).__name__, error))
        return 2
    try:
        width, height = system.getRecommendedRenderTargetSize()
        result = {"recommended_width": int(width), "recommended_height": int(height), "eyes": []}
        for name, eye in (("left", openvr.Eye_Left), ("right", openvr.Eye_Right)):
            mesh = system.getHiddenAreaMesh(eye, openvr.k_eHiddenAreaMesh_Standard)
            count = int(mesh.unTriangleCount)
            points = [[float(mesh.pVertexData[i].v[0]), float(mesh.pVertexData[i].v[1])] for i in range(count * 3)] if count else []
            hidden = sum(triangle_area(points[i], points[i + 1], points[i + 2]) for i in range(0, len(points), 3))
            result["eyes"].append({"eye": name, "triangles": count, "hidden_share": hidden, "vertices": points})
    finally:
        openvr.shutdown()
    with open(out_file, "w") as handle:
        json.dump(result, handle, indent=1)
    shares = ["%s %.1f%% in %d triangles" % (e["eye"], e["hidden_share"] * 100.0, e["triangles"]) for e in result["eyes"]]
    if not any(e["triangles"] for e in result["eyes"]):
        print("LENS MASK NONE: SteamVR has no hidden-area mesh for this headset (recommended target %d x %d an eye)"
              % (result["recommended_width"], result["recommended_height"]))
        return 2
    print("LENS MASK OK: hidden of each eye's picture: %s (recommended target %d x %d an eye)"
          % (", ".join(shares), result["recommended_width"], result["recommended_height"]))
    return 0


if __name__ == "__main__":
    sys.exit(main())
