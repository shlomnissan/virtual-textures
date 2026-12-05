set(shader_dir "${CMAKE_CURRENT_SOURCE_DIR}/shaders")
set(pbr_dir "${vglx_SOURCE_DIR}/src/shaders")
set(generated_shaders "${CMAKE_CURRENT_BINARY_DIR}/shaders")
file(GLOB shaders CONFIGURE_DEPENDS "${shader_dir}/*.vert" "${shader_dir}/*.frag")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
    ${shaders} "${pbr_dir}/pbr_material.vert" "${pbr_dir}/pbr_material.frag")

foreach(shader IN LISTS shaders)
    get_filename_component(name "${shader}" NAME)
    file(READ "${shader}" source)
    if(name MATCHES "^material\\.(vert|frag)$")
        # Use the pinned engine's PBR shaders, including its light and fog bindings.
        # Only the surface-map coordinates change for a virtual material.
        set(stage "${CMAKE_MATCH_1}")
        file(READ "${pbr_dir}/pbr_material.${stage}" pbr)
        set(features "#define USE_UV\n#define USE_NORMAL_MAP\n#define USE_ALBEDO_MAP\n#define USE_AO_MAP\n#define USE_ROUGHNESS_MAP\n#define USE_METALLIC_MAP")
        string(REPLACE "#pragma inject_attributes" "#pragma inject_attributes\n${features}" pbr "${pbr}")
        if(stage STREQUAL "frag")
            set(signature "void shadeSurface(vec4 albedo, vec4 tangentNormal, vec4 orm)")
            string(REPLACE "void main() {" "${signature} {" pbr "${pbr}")
            string(REPLACE "texture(u_AlbedoMap, v_TexCoords)" "albedo" pbr "${pbr}")
            string(REPLACE "texture(u_NormalMap, v_TexCoords)" "tangentNormal" pbr "${pbr}")
            foreach(map AO Roughness Metallic)
                string(REPLACE "texture(u_${map}Map, v_TexCoords)" "orm" pbr "${pbr}")
            endforeach()
            # A ShaderMaterial provides its own material parameters by name.
            foreach(parameter Material NormalIntensity AOIntensity EmissiveColor EmissiveIntensity)
                string(REPLACE "u_${parameter}" "u_Terrain${parameter}" pbr "${pbr}")
            endforeach()
        endif()
        string(REPLACE "#include \"vglx/pbr_material.${stage}\"" "${pbr}" source "${source}")
    endif()
    string(REPLACE "." "_" symbol "${name}")
    file(CONFIGURE OUTPUT "${generated_shaders}/${symbol}.h"
        CONTENT "#pragma once\ninline constexpr char _SHADER_${symbol}[] = R\"GLSL(${source})GLSL\";\n"
        @ONLY)
endforeach()
