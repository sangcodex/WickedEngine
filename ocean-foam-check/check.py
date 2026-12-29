"""Check actual GPU readbacks against foam composited over refracted water once."""

from pathlib import Path

import numpy as np


def read(label, mode):
    pixels = np.fromfile(Path(label) / f"{mode}.bin", dtype="<f4")
    assert np.isfinite(pixels).all()
    return pixels.reshape(3, 2, 257, 257, 4)


def sweep():
    stock, fixed = (read(name, "lit") for name in ("stock", "fixed"))
    raw0, raw1 = (read(name, "unlit") for name in ("stock", "fixed"))
    np.testing.assert_array_equal(raw0, raw1)
    np.testing.assert_array_equal(stock[..., 3], fixed[..., 3])
    np.testing.assert_array_equal(stock[..., 0, :], fixed[..., 0, :])
    np.testing.assert_array_equal(stock[..., -1, :], fixed[..., -1, :])
    np.testing.assert_array_equal(stock[:, :, 0], fixed[:, :, 0])
    np.testing.assert_array_equal(stock[2], fixed[2])
    np.testing.assert_array_equal(fixed[:, 0, -1], fixed[:, 1, -1])

    # Use a separate source-over construction for the expected value.
    water = np.array([[1.0, 0.0, 0.0], [0.0, 0.0, 1.0]])[:, None, None, :]
    background = np.array([0.125, 0.25, 0.375])
    mask = np.linspace(0, 1, 257)[None, None, :, None]
    t = np.linspace(0, 1, 257)[None, :, None, None]
    under = water * (1 - t) + background * t
    expected = 0.6 * mask + under * (1 - mask)
    for name, data in (("stock", stock), ("fixed", fixed)):
        color_error = np.abs(data[0, ..., :3] - expected)
        tint = np.abs(data[:, 0, -1, :, :3] - data[:, 1, -1, :, :3])
        print(
            name,
            "max error",
            color_error.max(),
            "max leak",
            tint.max(),
            "half coverage",
            data[0, :, -1, 128, :].tolist(),
        )
        if name == "stock":
            assert 0.249 < tint.max() < 0.251
        else:
            assert tint.max() == 0
            assert color_error.max() <= 0.0011
            # The existing shoreline fade scales the opaque contribution, preserving its ratio.
            for i, depth in enumerate([100, 0.1875, 0]):
                opacity = 1.0 - (1 - mask) * t
                scale = np.maximum(opacity - np.exp(-depth * 4.0), 0)
                ratio = np.divide(scale, opacity, out=np.zeros_like(scale), where=opacity != 0)
                edge = (expected - background) * ratio + background
                error = np.abs(data[i, ..., :3] - edge)
                print("depth", depth, "max error", error.max())
                assert error.max() <= 0.0011
    print("pixels per build", 2 * np.prod(stock.shape[:-1]), "verified, all controls identical")


def frames(version):
    raw = np.fromfile(Path(version) / "motion.bin", dtype="<f2")
    image = raw.reshape(32, 224, 768, 4)
    assert np.isfinite(image).all()
    return image


def motion():
    original = frames("stock")
    proposed = frames("fixed")
    mask = original[..., 3]
    np.testing.assert_array_equal(mask, proposed[..., 3])
    np.testing.assert_array_equal(mask[:, :, :384], mask[:, :, 384:])
    assert np.any(mask[1:] != mask[:-1], axis=(1, 2)).all()
    delta0 = original[..., :384, :3] - original[..., 384:, :3]
    delta1 = proposed[..., :384, :3] - proposed[..., 384:, :3]
    print(
        "unique mask values",
        len(np.unique(mask)),
        "partial pairs",
        np.count_nonzero((mask[:, :, :384] > 0) & (mask[:, :, :384] < 1)),
    )
    print("A/B unequal pairs", *(np.any(d != 0, axis=-1).sum() for d in (delta0, delta1)))
    print("max differences", np.abs(delta0).max(), np.abs(delta1).max())
    partial = (mask[:, :, :384] > 0) & (mask[:, :, :384] < 1)
    endpoints = (mask == 0) | (mask == 1)
    np.testing.assert_array_equal(original[endpoints], proposed[endpoints])
    print(
        "changed A/B pairs with partial coverage",
        *(np.any(d[partial] != 0, axis=-1).sum() for d in (delta0, delta1)),
    )
    assert np.count_nonzero(delta1[partial]) == 0
    assert np.count_nonzero(delta0[partial]) > 0
    assert np.abs(delta1).max() <= 2**-11
    assert np.abs(delta0).max() > 0.25

    with open("panels.rgb", "wb") as out:
        for a, b in zip(original, proposed):
            linear = np.clip(np.vstack([a, b])[..., :3].astype(np.float32), 0, 1)
            encoded = np.where(
                linear <= 0.0031308, linear * 12.92, 1.055 * np.power(linear, 1 / 2.4) - 0.055
            )
            out.write(np.rint(encoded * 255).astype("uint8").tobytes())


if __name__ == "__main__":
    sweep()
    motion()
