from __future__ import annotations

import sys
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts"))

from decode_telemetry_frame import crc16_ccitt_false, decode_frame  # noqa: E402


class TelemetryDecoderTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls) -> None:
        cls.fixture = bytes.fromhex((ROOT / "tests/fixtures/telemetry_v1.hex").read_text().strip())

    def test_checked_in_golden_fixture_decodes(self) -> None:
        decoded = decode_frame(self.fixture)
        self.assertEqual(decoded["version"], 1)
        self.assertEqual(decoded["sensor_id"], "temperature")
        self.assertEqual(decoded["sequence"], 0x01020304)
        self.assertEqual(decoded["timestamp_ms"], 0x11223344)
        self.assertEqual(decoded["value_milli"], -123456)
        self.assertEqual(decoded["crc16"], 0x31AC)

    def test_crc_standard_check_vector(self) -> None:
        self.assertEqual(crc16_ccitt_false(b"123456789"), 0x29B1)

    def test_rejects_bad_magic(self) -> None:
        frame = bytearray(self.fixture)
        frame[0] ^= 0x01
        with self.assertRaisesRegex(ValueError, "magic"):
            decode_frame(bytes(frame))

    def test_rejects_unsupported_version(self) -> None:
        frame = bytearray(self.fixture)
        frame[2] = 2
        with self.assertRaisesRegex(ValueError, "unsupported"):
            decode_frame(bytes(frame))

    def test_rejects_declared_length_mismatch(self) -> None:
        frame = bytearray(self.fixture)
        frame[3] = 18
        with self.assertRaisesRegex(ValueError, "declared"):
            decode_frame(bytes(frame))

    def test_rejects_crc_corruption(self) -> None:
        frame = bytearray(self.fixture)
        frame[18] ^= 0x01
        with self.assertRaisesRegex(ValueError, "CRC"):
            decode_frame(bytes(frame))

    def test_rejects_unknown_sensor_id(self) -> None:
        frame = bytearray(self.fixture)
        frame[4] = 0xFF
        frame[17:19] = crc16_ccitt_false(bytes(frame[:17])).to_bytes(2, "big")
        with self.assertRaisesRegex(ValueError, "sensor ID"):
            decode_frame(bytes(frame))

    def test_rejects_non_v1_lengths(self) -> None:
        for length in (0, 1, 18, 20, 32, 33):
            with self.subTest(length=length), self.assertRaises(ValueError):
                decode_frame(self.fixture[:length] if length <= len(self.fixture) else self.fixture + b"\x00" * (length - len(self.fixture)))

    def test_decodes_signed_int32_minimum(self) -> None:
        frame = bytearray(self.fixture)
        frame[13:17] = (-2**31).to_bytes(4, "big", signed=True)
        frame[17:19] = crc16_ccitt_false(bytes(frame[:17])).to_bytes(2, "big")
        self.assertEqual(decode_frame(bytes(frame))["value_milli"], -(2**31))


if __name__ == "__main__":
    unittest.main()
