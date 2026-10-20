# Asset loader dependencies

The checked-in headers are unmodified upstream release files. They are compiled only in the owning `.cpp` files, not in public game headers.

- cgltf 1.15 (MIT): https://github.com/jkuhlmann/cgltf/tree/v1.15
  - https://raw.githubusercontent.com/jkuhlmann/cgltf/v1.15/cgltf.h
  - License: LICENSE-cgltf.txt
- JSON for Modern C++ 3.12.0 (MIT): https://github.com/nlohmann/json/tree/v3.12.0
  - https://raw.githubusercontent.com/nlohmann/json/v3.12.0/single_include/nlohmann/json.hpp
  - License: LICENSE-json.txt

cgltf implements the glTF container/accessor parser. The game owns validation, skeleton sampling and rendering in GltfAsset.cpp and WorldModelAssets.cpp. nlohmann/json reads the authoring manifests in ModelCatalog.cpp.

Both license texts are copied into the executable's Licenses directory by the project deployment target. No runtime downloads or Python/Blender installation are required to load exported models.
