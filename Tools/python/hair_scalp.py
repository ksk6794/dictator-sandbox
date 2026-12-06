"""The scalp a groom lies on, from the face mesh's surface USandboxGroomStrands::ExportMeshSurface writes ("SMS1"), and
where on the head a point is: the height of a point over the skin along the skin's normal, and each root's place as an
angle about the head's vertical axis from the front (0, +y) to the back (180) and a height in cm. Pure numpy and scipy."""

import struct

import numpy as np
from scipy.spatial import cKDTree


def read_surface(path):
    with open(path, "rb") as handle:
        data = handle.read()
    if data[:4] != b"SMS1":
        raise ValueError(f"{path} is not a surface file")
    points, triangles = struct.unpack_from("<ii", data, 4)
    positions = np.frombuffer(data, dtype="<f4", count=3 * points, offset=12).reshape(-1, 3).astype(np.float64)
    corners = np.frombuffer(data, dtype="<i4", count=3 * triangles, offset=12 + 12 * points).reshape(-1, 3)
    return positions, corners


class Scalp:
    """The skin of the head above the face's lower edge, with a normal at each point (the area-weighted triangles')."""

    def __init__(self, positions, corners, min_z):
        a, b, c = (positions[corners[:, i]] for i in range(3))
        # Unreal winds a front face clockwise seen from outside: c - a by b - a points out of the skin
        face_normals = np.cross(c - a, b - a)
        normals = np.zeros_like(positions)
        for i in range(3):
            np.add.at(normals, corners[:, i], face_normals)
        length = np.linalg.norm(normals, axis=1)
        keep = (positions[:, 2] >= min_z) & (length > 0)
        self.points = positions[keep]
        self.normals = normals[keep] / length[keep, None]
        # The mesh carries the eyes, the teeth and the inside of the mouth: on the head's skin a normal points away from the
        # skull's centre; the rest is dropped.
        centre = np.array([0.0, 0.0, np.percentile(self.points[:, 2], 60)])
        outward = np.einsum("ij,ij->i", self.normals, self.points - centre) > 0
        self.points = self.points[outward]
        self.normals = self.normals[outward]
        self.tree = cKDTree(self.points)

    def without(self, drop):
        """The same skin less the points of the mask: a surface the strands are laid on that leaves a part of the skin out
        (the ears, hair_style.py's edge "ear")."""
        other = object.__new__(Scalp)
        other.points = self.points[~drop]
        other.normals = self.normals[~drop]
        other.tree = cKDTree(other.points)
        return other

    def nearest(self, query, k=6):
        """The skin's point and normal under each query point: the normal and the plane of the k nearest skin points, weighted
        by nearness, and the query point dropped onto that plane (not their mean: that would draw every point toward the
        mesh's vertices and lay the strands in rows along its edges)."""
        distance, index = self.tree.query(query, k=k)
        weight = 1.0 / np.maximum(distance, 1e-3)
        weight /= weight.sum(axis=1, keepdims=True)
        centre = np.einsum("ij,ijk->ik", weight, self.points[index])
        normal = np.einsum("ij,ijk->ik", weight, self.normals[index])
        normal /= np.linalg.norm(normal, axis=1, keepdims=True)
        point = query - np.einsum("ij,ij->i", query - centre, normal)[:, None] * normal
        return point, normal

    def height(self, query):
        point, normal = self.nearest(query)
        return np.einsum("ij,ij->i", query - point, normal), point, normal


def place(points):
    """Angle about the vertical from the front (+y, 0) to the back (180), the same both sides, in degrees; and z."""
    angle = np.degrees(np.arctan2(np.abs(points[:, 0]), points[:, 1]))
    return angle, points[:, 2]
