#!/usr/bin/env bash
set -euo pipefail

root="${1:-.}"

tree -a -J --gitignore --dirsfirst -P '*.[ch]' -I '.git|node_modules|.gitkeep' "$root" | python3 -c '
import hashlib, json, os, sys

def sha256_file(path):
    h = hashlib.sha256()
    with open(path, "rb") as f:
        for chunk in iter(lambda: f.read(65536), b""):
            h.update(chunk)
    return h.hexdigest()

def walk(nodes, base, prefix=""):
    total = len(nodes)
    for i, node in enumerate(nodes):
        last = (i == total - 1)
        connector = "└── " if last else "├── "
        name = node["name"]
        path = os.path.join(base, name)
        node_type = node.get("type")

        if node_type == "directory":
            print(f"{prefix}{connector}{name}/")
            ext = "    " if last else "│   "
            walk(node.get("contents", []), path, prefix + ext)
        elif node_type == "file" and os.path.isfile(path):
            digest = sha256_file(path)
            print(f"{prefix}{connector}{name}  [{digest[:12]}]")
        else:
            link_target = node.get("target")
            target = f" -> {link_target}" if link_target else ""
            print(f"{prefix}{connector}{name}{target}")

data = json.load(sys.stdin)
root_node = data[0]
print(root_node["name"])
walk(root_node.get("contents", []), sys.argv[1])
' "$root"
