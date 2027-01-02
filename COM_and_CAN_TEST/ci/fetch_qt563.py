#!/usr/bin/env python3
"""Download the required Qt 5.6.3 MinGW components directly via HTTP ranges."""

import argparse
import hashlib
import os
import re
import struct
import sys
import time
import urllib.request


QT_INSTALLER_URL = (
    "https://download.qt.io/archive/qt/5.6/5.6.3/"
    "qt-opensource-windows-x86-mingw492-5.6.3.exe"
)
MAGIC_COOKIE = bytes.fromhex("f868d6991c0a63c2")
TAIL_SIZE = 2 * 1024 * 1024
COLLECTION_METADATA_SIZE = 256 * 1024

QT_COLLECTION = "qt.563.win32_mingw49"
MINGW_COLLECTION = "qt.tools.win32_mingw492"

QT_RESOURCE_SUFFIXES = (
    "0d3dcompiler_47-x86.7z",
    "0i686-4.9.2-release-posix-dwarf-rt_v3-rev1-runtime.7z",
    "0opengl32sw-32.7z",
    "0qtbase-Windows-Windows_7-Mingw49-Windows-Windows_7-X86.7z",
    "0qtserialport-Windows-Windows_7-Mingw49-Windows-Windows_7-X86.7z",
    "0qttools-Windows-Windows_7-Mingw49-Windows-Windows_7-X86.7z",
)
MINGW_RESOURCE_SUFFIX = (
    "4.9.2-1i686-4.9.2-release-posix-dwarf-rt_v3-rev1.7z"
)


class RangeSource:
    def __init__(self, url=None, local_path=None):
        self.url = url
        self.local_path = local_path
        self.local_file = None
        if local_path:
            self.local_file = open(local_path, "rb")
            self.size = os.path.getsize(local_path)
        else:
            self.size = None

    def close(self):
        if self.local_file:
            self.local_file.close()

    def _open_remote(self, start, end):
        request = urllib.request.Request(
            self.url,
            headers={
                "Range": "bytes={}-{}".format(start, end),
                "User-Agent": "COM_and_CAN_TEST-Qt563-Fetcher/1.0",
            },
        )
        response = urllib.request.urlopen(request, timeout=120)
        status = getattr(response, "status", response.getcode())
        if status != 206:
            response.close()
            raise RuntimeError(
                "HTTP server did not return partial content for bytes {}-{} "
                "(status {})".format(start, end, status)
            )
        content_range = response.headers.get("Content-Range", "")
        match = re.match(r"bytes (\d+)-(\d+)/(\d+|\*)", content_range)
        if not match:
            response.close()
            raise RuntimeError(
                "Invalid Content-Range header: {}".format(content_range)
            )
        range_start = int(match.group(1))
        range_end = int(match.group(2))
        total = match.group(3)
        if total != "*":
            self.size = int(total)
        if range_start != start or range_end != end:
            response.close()
            raise RuntimeError(
                "Unexpected byte range {}-{}, requested {}-{}".format(
                    range_start, range_end, start, end
                )
            )
        return response

    def read_range(self, start, size):
        if size <= 0:
            return b""
        end = start + size - 1
        for attempt in range(3):
            try:
                if self.local_path:
                    self.local_file.seek(start)
                    data = self.local_file.read(size)
                    if len(data) != size:
                        raise RuntimeError("Short local read")
                    return data
                with self._open_remote(start, end) as response:
                    data = response.read()
                if len(data) != size:
                    raise RuntimeError(
                        "Short HTTP range read: {} != {}".format(len(data), size)
                    )
                return data
            except Exception:
                if attempt == 2:
                    raise
                time.sleep(2 * (attempt + 1))
        raise RuntimeError("Unreachable")

    def download_range(self, start, size, destination):
        end = start + size - 1
        for attempt in range(3):
            try:
                digest = hashlib.sha1()
                if self.local_path:
                    self.local_file.seek(start)
                    remaining = size
                    with open(destination, "wb") as output:
                        while remaining > 0:
                            chunk = self.local_file.read(min(1024 * 1024, remaining))
                            if not chunk:
                                raise RuntimeError("Short local read")
                            output.write(chunk)
                            digest.update(chunk)
                            remaining -= len(chunk)
                    return digest.hexdigest()
                with self._open_remote(start, end) as response:
                    remaining = size
                    with open(destination, "wb") as output:
                        while remaining > 0:
                            chunk = response.read(min(1024 * 1024, remaining))
                            if not chunk:
                                raise RuntimeError("Short HTTP range download")
                            output.write(chunk)
                            digest.update(chunk)
                            remaining -= len(chunk)
                return digest.hexdigest()
            except Exception:
                if attempt == 2:
                    raise
                time.sleep(2 * (attempt + 1))
        raise RuntimeError("Unreachable")


def read_string(buffer, position):
    if position + 8 > len(buffer):
        raise RuntimeError("Truncated string length")
    length = struct.unpack_from("<q", buffer, position)[0]
    position += 8
    if length < 0 or position + length > len(buffer):
        raise RuntimeError("Invalid string length: {}".format(length))
    value = buffer[position:position + length].decode("utf-8")
    return value, position + length


def parse_range(buffer, position):
    if position + 16 > len(buffer):
        raise RuntimeError("Truncated range descriptor")
    start_read, size = struct.unpack_from("<qq", buffer, position)
    return start_read, size


def parse_collections(tail, tail_start):
    cookie_position = tail.rfind(MAGIC_COOKIE)
    if cookie_position < 0:
        raise RuntimeError("Qt installer magic cookie was not found")

    end_of_binary_content = tail_start + cookie_position + len(MAGIC_COOKIE)
    header_position = end_of_binary_content - 32
    if header_position < tail_start:
        raise RuntimeError("Qt installer header lies outside downloaded tail")
    header = tail[
        header_position - tail_start:header_position - tail_start + 32
    ]
    meta_resources_count, binary_content_size = struct.unpack_from(
        "<qq", header, 0
    )
    marker = header[16:20]
    if marker != bytes.fromhex("33320212"):
        raise RuntimeError(
            "Unexpected Qt installer marker: {}".format(marker.hex())
        )

    end_of_executable = end_of_binary_content - binary_content_size
    segment_count = meta_resources_count + 2
    segment_position = header_position - segment_count * 16
    if segment_position < tail_start:
        raise RuntimeError("Qt installer segment table lies outside tail")
    segment_blob = tail[
        segment_position - tail_start:
        segment_position - tail_start + segment_count * 16
    ]
    segments = [
        parse_range(segment_blob, index * 16)
        for index in range(segment_count)
    ]

    collections_start = end_of_executable + segments[0][0]
    collections_size = segments[0][1]
    collections_offset = collections_start - tail_start
    if collections_offset < 0 or collections_offset + collections_size > len(tail):
        raise RuntimeError("Qt installer collections table lies outside tail")
    collections_blob = tail[
        collections_offset:collections_offset + collections_size
    ]

    count = struct.unpack_from("<q", collections_blob, 0)[0]
    position = 8
    collections = {}
    for _ in range(count):
        name, position = read_string(collections_blob, position)
        start_read, size = parse_range(collections_blob, position)
        position += 16
        collections[name] = (end_of_executable + start_read, size)
    return end_of_executable, collections


def parse_resources(source, end_of_executable, collection_start, collection_size):
    metadata_size = min(COLLECTION_METADATA_SIZE, collection_size)
    metadata = source.read_range(collection_start, metadata_size)
    count = struct.unpack_from("<q", metadata, 0)[0]
    position = 8
    resources = {}
    for _ in range(count):
        name, position = read_string(metadata, position)
        start_read, size = parse_range(metadata, position)
        position += 16
        resources[name] = (end_of_executable + start_read, size)
    return resources


def select_resources(collection_name, resources):
    selected = []
    if collection_name == QT_COLLECTION:
        suffixes = QT_RESOURCE_SUFFIXES
    elif collection_name == MINGW_COLLECTION:
        suffixes = (MINGW_RESOURCE_SUFFIX,)
    else:
        return selected

    for suffix in suffixes:
        matches = [
            (name, value)
            for name, value in resources.items()
            if name.endswith(suffix) and not name.endswith(".sha1")
        ]
        if len(matches) != 1:
            raise RuntimeError(
                "Expected one resource ending with {} in {}, found {}".format(
                    suffix, collection_name, len(matches)
                )
            )
        resource_name, resource_range = matches[0]
        checksum_name = resource_name + ".sha1"
        if checksum_name not in resources:
            raise RuntimeError(
                "Missing SHA1 resource for {}".format(resource_name)
            )
        selected.append(
            (
                collection_name,
                resource_name,
                resource_range,
                resources[checksum_name],
            )
        )
    return selected


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument(
        "--output",
        default="build/xp-qt563-downloads",
        help="Directory in which downloaded component archives are stored",
    )
    parser.add_argument(
        "--local-installer",
        help="Use an already downloaded Qt installer file for local testing",
    )
    parser.add_argument("--url", default=QT_INSTALLER_URL)
    args = parser.parse_args()

    output_dir = os.path.abspath(args.output)
    os.makedirs(output_dir, exist_ok=True)

    source = RangeSource(
        url=None if args.local_installer else args.url,
        local_path=(
            os.path.abspath(args.local_installer)
            if args.local_installer
            else None
        ),
    )
    try:
        if args.local_installer:
            tail_start = source.size - TAIL_SIZE
            if tail_start < 0:
                raise RuntimeError("Installer is smaller than expected")
            tail = source.read_range(tail_start, TAIL_SIZE)
        else:
            request = urllib.request.Request(
                source.url,
                headers={
                    "Range": "bytes=-{}".format(TAIL_SIZE),
                    "User-Agent": "COM_and_CAN_TEST-Qt563-Fetcher/1.0",
                },
            )
            with urllib.request.urlopen(request, timeout=120) as response:
                content_range = response.headers.get("Content-Range", "")
                match = re.match(
                    r"bytes (\d+)-(\d+)/(\d+)", content_range
                )
                if not match:
                    raise RuntimeError(
                        "Invalid tail Content-Range: {}".format(content_range)
                    )
                tail_start = int(match.group(1))
                source.size = int(match.group(3))
                tail = response.read()
            if len(tail) != int(match.group(2)) - tail_start + 1:
                raise RuntimeError("Short Qt installer tail download")

        end_of_executable, collections = parse_collections(tail, tail_start)
        selected = []
        for collection_name in (QT_COLLECTION, MINGW_COLLECTION):
            if collection_name not in collections:
                raise RuntimeError(
                    "Collection {} was not found in Qt installer".format(
                        collection_name
                    )
                )
            collection_start, collection_size = collections[collection_name]
            resources = parse_resources(
                source,
                end_of_executable,
                collection_start,
                collection_size,
            )
            selected.extend(
                select_resources(collection_name, resources)
            )

        for collection_name, name, (start, size), checksum_range in selected:
            base_name = os.path.basename(name)
            destination = os.path.join(output_dir, base_name)
            print(
                "Downloading {}/{} ({:.1f} MiB)...".format(
                    collection_name, base_name, size / (1024.0 * 1024.0)
                ),
                flush=True,
            )
            actual_sha1 = source.download_range(start, size, destination)
            checksum_start, checksum_size = checksum_range
            expected_sha1 = source.read_range(
                checksum_start, checksum_size
            ).decode("ascii").strip().split()[0].lower()
            if actual_sha1.lower() != expected_sha1:
                raise RuntimeError(
                    "SHA1 mismatch for {}: {} != {}".format(
                        base_name, actual_sha1, expected_sha1
                    )
                )

        print(
            "Qt 5.6.3 component download complete: {} files.".format(
                len(selected)
            ),
            flush=True,
        )
    finally:
        source.close()
    return 0


if __name__ == "__main__":
    try:
        sys.exit(main())
    except Exception as exc:
        print("Error: {}".format(exc), file=sys.stderr)
        sys.exit(1)
