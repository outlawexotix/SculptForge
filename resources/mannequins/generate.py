"""Regenerate the bundled mannequin OBJs from pinned CC0 MakeHuman assets."""

from collections import defaultdict
from math import cos, exp, radians, sin
from pathlib import Path
from urllib.request import urlopen


REVISION = "a8bc2d54ff0ac92e78ff71431b1023eda42bf482"
SOURCE = f"https://raw.githubusercontent.com/makehumancommunity/makehuman/{REVISION}/makehuman/data/"
OUTPUT = Path(__file__).resolve().parent


def read_asset(path):
    with urlopen(SOURCE + path, timeout=30) as response:
        return response.read().decode("utf-8")


def load_base():
    vertices, faces = [], []
    joints = defaultdict(set)
    group = ""
    for line in read_asset("3dobjs/base.obj").splitlines():
        if line.startswith("v "):
            vertices.append(tuple(map(float, line.split()[1:4])))
        elif line.startswith("g "):
            group = line.split()[1]
        elif line.startswith("f "):
            face = [int(part.split("/")[0]) - 1 for part in line.split()[1:]]
            if group == "body":
                faces.append(face)
            elif group in {"joint-l-shoulder", "joint-l-elbow"}:
                joints[group].update(face)
    return vertices, faces, joints


def morph(vertices, gender):
    positions = [list(point) for point in vertices]
    # Use a neutral facial starting point blended from the three base target sets.
    targets = [(f"{origin}-{gender}-young", 1 / 3)
               for origin in ("african", "asian", "caucasian")]
    strength = 0.92 if gender == "male" else 0.36
    targets += [
        (f"universal-{gender}-young-averagemuscle-averageweight", 1 - strength),
        (f"universal-{gender}-young-maxmuscle-averageweight", strength),
    ]
    for target, weight in targets:
        for line in read_asset(f"targets/macrodetails/{target}.target").splitlines():
            if not line.strip() or line.startswith("#"):
                continue
            index, *delta = line.split()
            point = positions[int(index)]
            for axis, amount in enumerate(delta):
                point[axis] += weight * float(amount)
    return positions


def center(positions, indices):
    return tuple(sum(positions[i][axis] for i in sorted(indices)) / len(indices)
                 for axis in range(3))


def smoothstep(lower, upper, value):
    t = min(1.0, max(0.0, (value - lower) / (upper - lower)))
    return t * t * (3 - 2 * t)


def profile(y, middle, width):
    return exp(-((y - middle) / width) ** 2)


def shape(positions, joints, gender):
    shoulder_x, shoulder_y, _ = center(positions, joints["joint-l-shoulder"])
    elbow_x, elbow_y, elbow_z = center(positions, joints["joint-l-elbow"])
    male = gender == "male"

    for i, (signed_x, y, z) in enumerate(positions):
        sign = -1 if signed_x < 0 else 1
        x = abs(signed_x)
        # Keep the elbow and shoulder rotations off the legs, including wide stances.
        arm_height = smoothstep(-1.0, 1.5, y + 2.0 * smoothstep(2.45, 3.25, x))
        # Ease the forearms toward the frontal plane, retaining the hands and fingers.
        elbow_blend = arm_height * smoothstep(elbow_x - 0.48, elbow_x + 0.63, x)
        angle = radians(32) * elbow_blend
        dy, dz = y - elbow_y, z - elbow_z
        y, z = elbow_y + dy * cos(angle) - dz * sin(angle), elbow_z + dy * sin(angle) + dz * cos(angle)

        # Close the shoulder angle a little and keep both legs in a natural stance.
        arm_blend = arm_height * smoothstep(shoulder_x - 0.28, shoulder_x + 0.72, x)
        angle = radians(-5 if male else -8) * arm_blend
        dx, dy = x - shoulder_x, y - shoulder_y
        x, y = shoulder_x + dx * cos(angle) - dy * sin(angle), shoulder_y + dx * sin(angle) + dy * cos(angle)
        leg_blend = (1 - smoothstep(-7.8, -0.25, y)) * smoothstep(0.0, 0.8, x)
        x *= 1 - (0.14 if male else 0.26) * leg_blend

        # Tune rib cage, waist and pelvis independently from the facial and limb proportions.
        torso = 1 - arm_blend
        if male:
            x *= 1 + torso * (0.075 * profile(y, 4.55, 1.45) - 0.025 * profile(y, 1.65, 1.0))
            z += (z - 0.35) * 0.055 * torso * profile(y, 4.0, 1.35)
            z += male_anatomy(x, y, z)
        else:
            x *= 1 + torso * (0.048 * profile(y, -0.10, 0.95) - 0.045 * profile(y, 1.95, 0.95))
        positions[i] = (sign * x, y, z)


def male_anatomy(x, y, z):
    front = smoothstep(0.48, 1.18, z)
    back = 1 - smoothstep(-0.82, -0.35, z)
    pectoral = 0.34 * profile(x, 0.89, 0.66) * profile(y, 4.05 - 0.14 * x, 0.55)
    abdomen = 0.10 * profile(x, 0.34, 0.30) * sum(
        profile(y, height, 0.27) for height in (1.35, 2.07, 2.78)
    )
    quadriceps = 0.19 * profile(x, 1.07, 0.43) * profile(y, -1.97, 1.30)
    lats = 0.24 * profile(x, 0.96, 0.54) * profile(y, 3.72 + 0.48 * x, 0.88)
    return front * (pectoral + abdomen + quadriceps) - back * lats


def write_obj(path, positions, faces, gender):
    used = sorted({i for face in faces for i in face})
    index_map = {index: offset for offset, index in enumerate(used, start=1)}
    bottom = min(positions[i][1] for i in used)
    top = max(positions[i][1] for i in used)
    scale = (5.1 if gender == "male" else 4.85) / (top - bottom)
    with path.open("w", encoding="ascii", newline="\n") as out:
        out.write(f"# SculptForge {gender} mannequin\n")
        out.write(f"# Derived from MakeHuman CC0 core assets, commit {REVISION}.\n")
        for index in used:
            x, y, z = positions[index]
            out.write(f"v {x * scale:.6f} {(y - bottom - (top-bottom)/2)*scale:.6f} {(z-0.5)*scale:.6f}\n")
        for face in faces:
            out.write("f " + " ".join(str(index_map[index]) for index in face) + "\n")


def main():
    vertices, faces, joints = load_base()
    for gender in ("male", "female"):
        positions = morph(vertices, gender)
        shape(positions, joints, gender)
        write_obj(OUTPUT / f"{gender}.obj", positions, faces, gender)


if __name__ == "__main__":
    main()
