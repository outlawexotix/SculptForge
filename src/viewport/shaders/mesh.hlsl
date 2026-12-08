cbuffer FrameConstants : register(b0) {
    row_major float4x4 model;
    row_major float4x4 viewProj;
    float4 cameraPos;
    float4 keyLightDir;
    float4 baseColor;
};

struct MeshVSInput {
    float3 position : POSITION;
    float3 normal : NORMAL;
    float3 color : COLOR;
    float mask : TEXCOORD0;
};

struct MeshVSOutput {
    float4 clipPos : SV_POSITION;
    float3 worldPos : TEXCOORD0;
    float3 worldNormal : TEXCOORD1;
    float3 vertexColor : COLOR;
    float mask : TEXCOORD2;
};

MeshVSOutput VSMesh(MeshVSInput input) {
    MeshVSOutput output;
    float4 worldPos = mul(float4(input.position, 1.0f), model);
    output.worldPos = worldPos.xyz;
    output.worldNormal = normalize(mul(float4(input.normal, 0.0f), model).xyz);
    output.vertexColor = input.color;
    output.mask = input.mask;
    output.clipPos = mul(worldPos, viewProj);
    return output;
}

float4 PSMesh(MeshVSOutput input, bool isFrontFace : SV_IsFrontFace) : SV_TARGET {
    float3 n = normalize(input.worldNormal);
    if (!isFrontFace) {
        n = -n;
    }

    float3 v = normalize(cameraPos.xyz - input.worldPos);
    float3 keyDir = normalize(keyLightDir.xyz);
    float3 fillDir = normalize(float3(-0.65f, 0.35f, -0.55f));
    float3 rimDir = normalize(float3(0.0f, 0.55f, -0.85f));

    float keyNdotL = saturate(dot(n, keyDir));
    float keyWrap = saturate((dot(n, keyDir) + 0.25f) / 1.25f);
    float fillNdotL = saturate(dot(n, fillDir)) * 0.28f;

    float3 halfVec = normalize(keyDir + v);
    float spec = pow(saturate(dot(n, halfVec)), 36.0f) * 0.22f * keyNdotL;

    float fresnel = pow(1.0f - saturate(dot(n, v)), 3.2f);
    float rim = fresnel * saturate(dot(n, rimDir) * 0.5f + 0.5f) * 0.26f;

    float hemi = n.y * 0.5f + 0.5f;
    float3 ambient = lerp(float3(0.11f, 0.12f, 0.14f), float3(0.22f, 0.23f, 0.25f), hemi);

    // Per-vertex polypaint modulated by active/inactive tint, then darkened by mask.
    float3 albedo = input.vertexColor * baseColor.rgb;
    float m = saturate(input.mask);
    albedo = lerp(albedo, albedo * 0.28f + float3(0.05f, 0.06f, 0.08f), m);

    float3 color = albedo * (ambient + keyWrap * 0.78f + fillNdotL * float3(0.75f, 0.84f, 0.96f))
                 + float3(1.0f, 0.97f, 0.93f) * spec * (1.0f - 0.6f * m)
                 + float3(0.68f, 0.78f, 0.92f) * rim;

    color = color / (color + 0.45f) * 1.38f;
    return float4(saturate(color), 1.0f);
}

struct LineVSInput {
    float3 position : POSITION;
    float4 color : COLOR;
};

struct LineVSOutput {
    float4 clipPos : SV_POSITION;
    float4 color : COLOR;
};

LineVSOutput VSLine(LineVSInput input) {
    LineVSOutput output;
    output.clipPos = mul(float4(input.position, 1.0f), viewProj);
    output.color = input.color;
    return output;
}

float4 PSLine(LineVSOutput input) : SV_TARGET {
    return input.color;
}
