"""Caratulas cuadradas para .abdbank generadas a partir del propio audio.

El contrato expone `coverWebpDataUrl` en el banco y en cada drumKit
(AbdStructuredRomplerBank / McxDrumKitPatch). El parser de WebUI la lee con
fallback al cover del banco; ABDNeuModMakr valida que sea un data URL de
imagen webp/png con dimensiones <= 2048.

La imagen es una huella determinista: envolventes RMS de hasta 48 muestras
reales del banco, sobre un fondo con el color de la categoria Hartmann.
No se descarga nada y no se altera ninguna muestra.
"""
from __future__ import annotations

import base64
import io
import struct

import numpy as np
from PIL import Image, ImageDraw, ImageFont

SIZE = 256
WAVE_POINTS = 64
MAX_WAVES = 48

CATEGORY_COLORS = {
    0: (96, 190, 225), 1: (130, 200, 150), 2: (225, 190, 110),
    3: (210, 145, 110), 4: (160, 150, 225), 5: (150, 195, 235),
    6: (140, 215, 195), 7: (225, 130, 190), 8: (255, 170, 60),
    9: (165, 130, 255),
}


def wav_chunks(data: bytes):
    if len(data) < 12 or data[:4] != b"RIFF" or data[8:12] != b"WAVE":
        return
    pos = 12
    while pos + 8 <= len(data):
        cid = data[pos:pos + 4]
        size = struct.unpack_from("<I", data, pos + 4)[0]
        if size > len(data) - pos - 8:
            return
        yield cid, data[pos + 8:pos + 8 + size]
        pos += 8 + size + (size & 1)


def wav_mono_envelope(data: bytes, points: int = WAVE_POINTS) -> np.ndarray | None:
    """Envolvente RMS mono de una muestra PCM16/PCM24/float32."""
    tag = bits = channels = None
    pcm = None
    for cid, body in wav_chunks(data):
        if cid == b"fmt " and len(body) >= 16:
            tag, channels, _rate, _br, _ba, bits = struct.unpack_from("<HHIIHH", body, 0)
        elif cid == b"data":
            pcm = body
    if tag is None or pcm is None or channels is None or bits is None:
        return None
    if tag == 1 and bits == 16:
        samples = np.frombuffer(pcm[:len(pcm) // 2 * 2], dtype="<i2").astype(np.float64) / 32768.0
    elif tag == 1 and bits == 24:
        n = len(pcm) // 3
        if not n:
            return None
        b = np.frombuffer(pcm[:n * 3], dtype=np.uint8).reshape(n, 3).astype(np.int64)
        samples = ((b[:, 2] << 16) | (b[:, 1] << 8) | b[:, 0])
        samples = np.where(samples >= 0x800000, samples - 0x1000000, samples).astype(np.float64) / 8388608.0
    elif tag == 3 and bits == 32:
        samples = np.frombuffer(pcm[:len(pcm) // 4 * 4], dtype="<f4").astype(np.float64)
    else:
        return None
    n = (len(samples) // channels) * channels
    if n == 0:
        return None
    samples = samples[:n].reshape(-1, channels).mean(axis=1)
    if samples.size < points:
        samples = np.pad(samples, (0, points - samples.size))
    chunks = np.array_split(samples, points)
    env = np.array([np.sqrt(np.mean(np.square(c)) + 1e-12) for c in chunks])
    peak = float(env.max())
    if peak <= 1e-9:
        return None
    return np.clip(env / peak, 0.0, 1.0)


def _font(size: int):
    try:
        return ImageFont.load_default(size=size)
    except TypeError:
        return ImageFont.load_default()


def make_cover_data_url(
    wav_blobs: list[bytes],
    bank_name: str,
    category_id: int = 8,
) -> str:
    """Devuelve un data URL WebP cuadrado, o PNG si Pillow no tiene WebP."""
    color = CATEGORY_COLORS.get(int(category_id), CATEGORY_COLORS[0])
    img = Image.new("RGB", (SIZE, SIZE), (12, 16, 24))
    px = img.load()
    for y in range(SIZE):
        t = y / (SIZE - 1)
        base = (int(14 + 12 * t), int(18 + 12 * t), int(28 + 18 * t))
        for x in range(SIZE):
            px[x, y] = base
    draw = ImageDraw.Draw(img, "RGBA")

    draw.ellipse((18, 18, SIZE - 18, SIZE - 18), outline=(*color, 70), width=1)
    draw.ellipse((38, 38, SIZE - 38, SIZE - 38), outline=(*color, 35), width=1)

    envelopes = []
    for blob in wav_blobs[:MAX_WAVES]:
        env = wav_mono_envelope(blob)
        if env is not None:
            envelopes.append(env)
    if not envelopes:
        envelopes = [np.linspace(0.1, 0.6, WAVE_POINTS)]

    xs = np.linspace(28, SIZE - 28, WAVE_POINTS)
    top, bottom = 40.0, 208.0
    step = (bottom - top) / max(len(envelopes) - 1, 1)
    for i, env in enumerate(envelopes):
        y = top + i * step
        amp = 2.5 + env * (step * 0.44)
        upper = [(float(x), float(y - a)) for x, a in zip(xs, amp)]
        lower = [(float(x), float(y + a)) for x, a in zip(xs, amp)]
        alpha = int(110 + 110 * (i / max(len(envelopes) - 1, 1)))
        tint = tuple(int(color[c] * (0.75 + 0.25 * i / max(len(envelopes) - 1, 1))) for c in range(3))
        draw.line(upper + lower[::-1], fill=(*tint, alpha), width=1, joint="curve")

    draw.rectangle((0, 0, SIZE, 5), fill=(*color, 255))
    draw.text((18, 13), "ABDSYNTHS / ROM", font=_font(11), fill=(*color, 235))
    label = " ".join(str(bank_name).split())
    if len(label) > 26:
        label = label[:25] + "…"
    draw.text((18, SIZE - 27), label, font=_font(14), fill=(235, 240, 250, 255))
    draw.text((18, SIZE - 13), f"{len(wav_blobs)} SAMPLES", font=_font(9), fill=(*color, 200))

    buf = io.BytesIO()
    try:
        img.save(buf, format="WEBP", quality=82, method=4)
        mime = "webp"
        if buf.tell() > 110_000:
            buf = io.BytesIO()
            img.save(buf, format="WEBP", quality=58, method=6)
    except Exception:
        buf = io.BytesIO()
        img.save(buf, format="PNG", optimize=True)
        mime = "png"
    payload = base64.b64encode(buf.getvalue()).decode("ascii")
    return f"data:image/{mime};base64,{payload}"


def embed_cover(manifest: dict, data_url: str) -> None:
    """Embebe la caratula en el banco y en sus kits (los tonos usan fallback)."""
    manifest["coverWebpDataUrl"] = data_url
    for kit in manifest.get("drumKits", []) or []:
        if isinstance(kit, dict):
            kit["coverWebpDataUrl"] = data_url


def cover_ok(value: object) -> bool:
    if not isinstance(value, str) or len(value) > 300_000:
        return False
    head, sep, payload = value.partition(",")
    if not sep or head not in ("data:image/webp;base64", "data:image/png;base64"):
        return False
    try:
        raw = base64.b64decode(payload, validate=True)
    except Exception:
        return False
    try:
        img = Image.open(io.BytesIO(raw))
        return img.width == img.height and 0 < img.width <= 2048
    except Exception:
        return False
