"""Choose a complete local Proton installation without changing Steam settings."""
import os
import re


def executable(path):
    return path.is_file() and os.access(path, os.X_OK)


def resolve(steam):
    common = steam / "steamapps/common"
    runtime = common / "SteamLinuxRuntime_4/_v2-entry-point"
    if not executable(runtime):
        raise FileNotFoundError("Steam Linux Runtime 4 is missing or not executable")
    versions = []
    for folder in (steam / "compatibilitytools.d").glob("GE-Proton11-*"):
        found = re.fullmatch(r"GE-Proton11-(\d+)", folder.name)
        if found:
            versions.append((int(found[1]), folder))
    candidates = [p for _, p in sorted(versions, reverse=True)]
    candidates.extend([common / "Proton 11.0", common / "Proton - Experimental"])
    for folder in candidates:
        if executable(folder / "proton") and executable(folder / "files/bin/wine"):
            return runtime, folder / "proton"
    raise FileNotFoundError("No usable GE-Proton 11, Proton 11.0 or Proton Experimental installation")
