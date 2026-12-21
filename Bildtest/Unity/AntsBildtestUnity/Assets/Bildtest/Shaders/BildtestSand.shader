// Bildtest-Kopie von Assets/AntSim/Shaders/AntSimSand.shader (Unity-Prototyp).
// Unterschied: Licht über URPs eigene PBR-Funktion (alle Lichter, Schatten, SSAO, Spiegelungen) und
// Surface Cache GI (Echtzeit-Abprall-Licht aus Unity 6.7) statt nur Hauptlicht + Umgebungsfarbe.
// Material und Körner sind unverändert.
//
// Sand mit fotografierten Materialien (URP).
//
// Grundlage sind echte Fotos (Poly Haven, CC0, siehe Assets/AntSim/Resources/Sand/QUELLEN.md):
//  - Korn-Ebene: ein Kieselboden, stark verkleinert (Kachel 3,5 cm statt 3 m). Aus 0,5–2 cm großen Kieseln
//    werden 0,1–0,4 mm große Körner – so sieht Sand unter der Lupe aus. Mit Relief (Normal-Map),
//    Rauheit und Schatten zwischen den Körnern (AO) aus dem Foto.
//  - Farb-Ebene: ein brauner Sandboden, groß gezogen, liefert die Farbe und weiche Flecken.
//  - Feinstruktur: Beim starken Reinzoomen (ein Foto-Pixel größer als ein Bildpunkt) kommt dasselbe Foto
//    noch einmal 7× kleiner dazu, damit Körner nicht verschwimmen, sondern eine raue Oberfläche zeigen.
// Beide werden in Weltkoordinaten von drei Seiten aufgelegt (triplanar): keine UVs, keine verzogenen
// Stellen an schrägen Gangwänden, keine Nähte.
// Feuchte kommt fließend aus dem Mesh (UV-Kanal 1: x = Feuchte, y = Anteil loser Krümel), daher gibt es
// keine eckigen nassen Flecken: nasser Sand wird dunkler und glänzt leicht.
Shader "Bildtest/Sand"
{
    Properties
    {
        [NoScaleOffset] _DetailAlbedo("Körner (Farbe)", 2D) = "grey" {}
        [NoScaleOffset][Normal] _DetailNormal("Körner (Relief)", 2D) = "bump" {}
        [NoScaleOffset] _DetailARM("Körner (AO / Rauheit / Metall)", 2D) = "white" {}
        [NoScaleOffset] _MacroAlbedo("Sandfarbe (groß)", 2D) = "grey" {}
        _DetailTile("Korn-Kachel (cm)", Float) = 3.5
        _MicroScale("Feinstruktur (x kleiner)", Float) = 7.3
        _MicroStrength("Feinstruktur beim Reinzoomen", Range(0, 1)) = 0.45
        _MacroTile("Farb-Kachel (cm)", Float) = 23
        _DetailMean("Mittelfarbe Körner (linear)", Vector) = (0.3156, 0.2556, 0.165, 0)
        _MacroMean("Mittelfarbe Sand (linear)", Vector) = (0.3245, 0.1741, 0.0865, 0)
        _BaseColor("Farbe (Faktor)", Color) = (1, 1, 1, 1)
        _Brightness("Helligkeit", Range(0, 2)) = 0.8
        _GrainColor("Korn-Farbunterschiede", Range(0, 1)) = 0.75
        _NormalStrength("Relief", Range(0, 2)) = 1.0
        _AOStrength("Schatten zwischen Körnern", Range(0, 1)) = 1.0
        _WetDarken("Nass: Helligkeit", Range(0, 1)) = 0.42
        _WetSmoothness("Nass: Glanz", Range(0, 1)) = 0.55
        _Smoothness("Glanz (zusätzlich)", Range(0, 1)) = 0
        _BlendSharpness("Übergang der Seiten", Range(1, 16)) = 6
        [HideInInspector] _BaseMap("Grundfarbe (für Surface Cache GI)", 2D) = "grey" {}
    }

    SubShader
    {
        Tags { "RenderType" = "Opaque" "RenderPipeline" = "UniversalPipeline" "Queue" = "Geometry" }

        HLSLINCLUDE
        #include "Packages/com.unity.render-pipelines.universal/ShaderLibrary/Core.hlsl"

        CBUFFER_START(UnityPerMaterial)
            float _DetailTile;
            float _MicroScale;
            half _MicroStrength;
            float _MacroTile;
            float4 _DetailMean;
            float4 _MacroMean;
            half4 _BaseColor;
            half _Brightness;
            half _GrainColor;
            half _NormalStrength;
            half _AOStrength;
            half _WetDarken;
            half _WetSmoothness;
            half _Smoothness;
            half _BlendSharpness;
        CBUFFER_END
        ENDHLSL

        Pass
        {
            Name "ForwardLit"
            Tags { "LightMode" = "UniversalForward" }

            HLSLPROGRAM
            #pragma target 3.5
            #pragma vertex SandVert
            #pragma fragment SandFrag
            #pragma multi_compile _ _MAIN_LIGHT_SHADOWS _MAIN_LIGHT_SHADOWS_CASCADE _MAIN_LIGHT_SHADOWS_SCREEN
            #pragma multi_compile _ _ADDITIONAL_LIGHTS_VERTEX _ADDITIONAL_LIGHTS
            #pragma multi_compile_fragment _ _ADDITIONAL_LIGHT_SHADOWS
            #pragma multi_compile_fragment _ _SHADOWS_SOFT _SHADOWS_SOFT_LOW _SHADOWS_SOFT_MEDIUM _SHADOWS_SOFT_HIGH
            #pragma multi_compile_fragment _ _SCREEN_SPACE_OCCLUSION
            #pragma multi_compile_fragment _ _REFLECTION_PROBE_BLENDING
            #pragma multi_compile_fragment _ _REFLECTION_PROBE_BOX_PROJECTION
            #pragma multi_compile _ _CLUSTER_LIGHT_LOOP
            #pragma multi_compile_fragment _ _LIGHT_LAYERS
            // Surface Cache GI (Unity 6.7, Handbuch "Add Surface Cache lighting to a custom shader")
            #pragma multi_compile_fragment _ _SCREEN_SPACE_IRRADIANCE
            #pragma multi_compile_fog
            #pragma multi_compile_instancing

            #include "Packages/com.unity.render-pipelines.universal/ShaderLibrary/Lighting.hlsl"

            TEXTURE2D(_DetailAlbedo); SAMPLER(sampler_DetailAlbedo);
            TEXTURE2D(_DetailNormal); SAMPLER(sampler_DetailNormal);
            TEXTURE2D(_DetailARM);    SAMPLER(sampler_DetailARM);
            TEXTURE2D(_MacroAlbedo);  SAMPLER(sampler_MacroAlbedo);

            struct Attributes
            {
                float4 positionOS : POSITION;
                float3 normalOS : NORMAL;
                float2 wetness : TEXCOORD1;   // x = Feuchte 0..1, y = Anteil loser Krümel
                UNITY_VERTEX_INPUT_INSTANCE_ID
            };

            struct Varyings
            {
                float4 positionCS : SV_POSITION;
                float3 positionWS : TEXCOORD0;
                float3 normalWS : TEXCOORD1;
                float2 wetness : TEXCOORD2;
                float fogFactor : TEXCOORD3;
                UNITY_VERTEX_INPUT_INSTANCE_ID
            };

            Varyings SandVert(Attributes v)
            {
                Varyings o = (Varyings)0;
                UNITY_SETUP_INSTANCE_ID(v);
                UNITY_TRANSFER_INSTANCE_ID(v, o);
                VertexPositionInputs pos = GetVertexPositionInputs(v.positionOS.xyz);
                o.positionCS = pos.positionCS;
                o.positionWS = pos.positionWS;
                o.normalWS = TransformObjectToWorldNormal(v.normalOS);
                o.wetness = v.wetness;
                o.fogFactor = ComputeFogFactor(pos.positionCS.z);
                return o;
            }

            // Gewichte der drei Projektionen (von oben, von der Seite, von vorn)
            float3 TriWeights(float3 n)
            {
                float3 w = pow(abs(n), _BlendSharpness);
                return w / max(w.x + w.y + w.z, 1e-5);
            }

            half4 SandFrag(Varyings i) : SV_Target
            {
                UNITY_SETUP_INSTANCE_ID(i);
                float3 n = normalize(i.normalWS);
                float3 w = TriWeights(n);
                float3 axisSign = float3(n.x < 0 ? -1.0 : 1.0, n.y < 0 ? -1.0 : 1.0, n.z < 0 ? -1.0 : 1.0);

                // ---- Korn-Ebene: Koordinaten je Projektion (Spiegelung je Seite, damit das Relief stimmt) ----
                float3 pd = i.positionWS / max(_DetailTile, 1e-3);
                float2 uvX = pd.zy; uvX.x *= axisSign.x;
                float2 uvY = pd.xz; uvY.x *= axisSign.y;
                float2 uvZ = pd.xy; uvZ.x *= -axisSign.z;
                // leicht versetzt, damit die drei Seiten nicht dieselben Körner zeigen
                uvY += float2(0.37, 0.71);
                uvZ += float2(0.53, 0.19);

                half3 albX = SAMPLE_TEXTURE2D(_DetailAlbedo, sampler_DetailAlbedo, uvX).rgb;
                half3 albY = SAMPLE_TEXTURE2D(_DetailAlbedo, sampler_DetailAlbedo, uvY).rgb;
                half3 albZ = SAMPLE_TEXTURE2D(_DetailAlbedo, sampler_DetailAlbedo, uvZ).rgb;
                half3 detail = albX * w.x + albY * w.y + albZ * w.z;

                half3 armX = SAMPLE_TEXTURE2D(_DetailARM, sampler_DetailARM, uvX).rgb;
                half3 armY = SAMPLE_TEXTURE2D(_DetailARM, sampler_DetailARM, uvY).rgb;
                half3 armZ = SAMPLE_TEXTURE2D(_DetailARM, sampler_DetailARM, uvZ).rgb;
                half3 arm = armX * w.x + armY * w.y + armZ * w.z;

                // Feinstruktur nur beim starken Reinzoomen: wie viele Foto-Pixel fallen auf einen Bildpunkt?
                float texelsPerPixel = length(fwidth(pd)) * 2048.0;
                half micro = (half)(saturate(1.5 - texelsPerPixel) * _MicroStrength);
                float2 mo = float2(0.31, 0.83);
                half3 tnMicroX = UnpackNormalScale(SAMPLE_TEXTURE2D(_DetailNormal, sampler_DetailNormal, uvX * _MicroScale + mo), micro);
                half3 tnMicroY = UnpackNormalScale(SAMPLE_TEXTURE2D(_DetailNormal, sampler_DetailNormal, uvY * _MicroScale + mo), micro);
                half3 tnMicroZ = UnpackNormalScale(SAMPLE_TEXTURE2D(_DetailNormal, sampler_DetailNormal, uvZ * _MicroScale + mo), micro);
                half3 microAlb = SAMPLE_TEXTURE2D(_DetailAlbedo, sampler_DetailAlbedo, uvX * _MicroScale + mo).rgb * w.x
                               + SAMPLE_TEXTURE2D(_DetailAlbedo, sampler_DetailAlbedo, uvY * _MicroScale + mo).rgb * w.y
                               + SAMPLE_TEXTURE2D(_DetailAlbedo, sampler_DetailAlbedo, uvZ * _MicroScale + mo).rgb * w.z;
                half microLum = dot(microAlb, half3(0.3h, 0.5h, 0.2h)) / max(dot((half3)_DetailMean.rgb, half3(0.3h, 0.5h, 0.2h)), 1e-3h);
                detail *= lerp(1.0h, microLum, micro);

                // Relief: "Whiteout"-Mischung der drei Normal-Maps (nach Ben Golus), Feinstruktur dazu
                half3 tnX = UnpackNormalScale(SAMPLE_TEXTURE2D(_DetailNormal, sampler_DetailNormal, uvX), _NormalStrength);
                half3 tnY = UnpackNormalScale(SAMPLE_TEXTURE2D(_DetailNormal, sampler_DetailNormal, uvY), _NormalStrength);
                half3 tnZ = UnpackNormalScale(SAMPLE_TEXTURE2D(_DetailNormal, sampler_DetailNormal, uvZ), _NormalStrength);
                tnX.xy += tnMicroX.xy;
                tnY.xy += tnMicroY.xy;
                tnZ.xy += tnMicroZ.xy;
                tnX.x *= axisSign.x;
                tnY.x *= axisSign.y;
                tnZ.x *= -axisSign.z;
                tnX = half3(tnX.xy + n.zy, abs(tnX.z) * n.x);
                tnY = half3(tnY.xy + n.xz, abs(tnY.z) * n.y);
                tnZ = half3(tnZ.xy + n.xy, abs(tnZ.z) * n.z);
                float3 nb = normalize(tnX.zyx * w.x + tnY.xzy * w.y + tnZ.xyz * w.z);

                // ---- Farb-Ebene: großflächige Sandfarbe ----
                float3 pm = i.positionWS / max(_MacroTile, 1e-3);
                half3 macro = SAMPLE_TEXTURE2D(_MacroAlbedo, sampler_MacroAlbedo, pm.zy).rgb * w.x
                            + SAMPLE_TEXTURE2D(_MacroAlbedo, sampler_MacroAlbedo, pm.xz).rgb * w.y
                            + SAMPLE_TEXTURE2D(_MacroAlbedo, sampler_MacroAlbedo, pm.xy).rgb * w.z;

                // Körner tragen Struktur und Farbunterschiede, die Grundfarbe kommt vom braunen Sand.
                half3 grainRel = detail / max((half3)_DetailMean.rgb, 1e-3);
                half grainLum = dot(grainRel, half3(0.3, 0.5, 0.2));
                grainRel = lerp(grainLum.xxx, grainRel, _GrainColor);
                half3 albedo = macro * grainRel * _Brightness * _BaseColor.rgb;

                // ---- Feuchte (fließend) und lose Krümel ----
                half moist = saturate((half)i.wetness.x);
                half loose = saturate((half)i.wetness.y);
                half wet = smoothstep(0.1h, 0.9h, moist);
                albedo *= lerp(1.0h, _WetDarken, wet);
                albedo = lerp(albedo, albedo * albedo / max(dot(albedo, half3(0.33h, 0.33h, 0.34h)), 1e-3) * 0.9h, wet * 0.25h); // nass: satter
                albedo *= lerp(1.0h, 1.08h, loose * (1.0h - wet)); // lose, trockene Krümel sind etwas heller

                half occlusion = lerp(1.0h, arm.r, _AOStrength);
                occlusion *= lerp(1.0h, 0.85h, loose); // lockere Krümel: mehr Hohlräume
                half smoothness = saturate((1.0h - arm.g) + _Smoothness + _WetSmoothness * wet * wet);

                // ---- Licht: URP-PBR (alle Lichter mit Schatten, SSAO, Spiegelungen) + Surface Cache GI ----
                InputData inputData = (InputData)0;
                inputData.positionWS = i.positionWS;
                inputData.positionCS = i.positionCS;
                inputData.normalWS = nb;
                inputData.viewDirectionWS = GetWorldSpaceNormalizeViewDir(i.positionWS);
                inputData.shadowCoord = TransformWorldToShadowCoord(i.positionWS);
                inputData.fogCoord = i.fogFactor;
                inputData.normalizedScreenSpaceUV = GetNormalizedScreenSpaceUV(i.positionCS);
                inputData.shadowMask = half4(1, 1, 1, 1);
            #if defined(_SCREEN_SPACE_IRRADIANCE)
                GIParams giParams = (GIParams)0;
                giParams.positionWS = inputData.positionWS;
                giParams.normalWS = inputData.normalWS;
                giParams.viewDirWS = inputData.viewDirectionWS;
                giParams.positionSS = i.positionCS.xy;
                giParams.isSurfaceTypeTransparent = false;
                InitializeBakedGI(giParams, inputData.bakedGI, inputData.shadowMask);
            #else
                inputData.bakedGI = SampleSH(nb);
            #endif

                SurfaceData surface = (SurfaceData)0;
                surface.albedo = albedo;
                surface.specular = half3(0, 0, 0);
                surface.metallic = 0;
                surface.smoothness = smoothness;
                surface.occlusion = occlusion;
                surface.normalTS = half3(0, 0, 1);
                surface.alpha = 1;
                half4 color = UniversalFragmentPBR(inputData, surface);
                color.rgb = MixFog(color.rgb, inputData.fogCoord);
                return half4(color.rgb, 1.0h);
            }
            ENDHLSL
        }

        Pass
        {
            Name "ShadowCaster"
            Tags { "LightMode" = "ShadowCaster" }
            ZWrite On
            ZTest LEqual
            ColorMask 0

            HLSLPROGRAM
            #pragma target 3.5
            #pragma vertex ShadowVert
            #pragma fragment ShadowFrag
            #pragma multi_compile_instancing
            #pragma multi_compile_vertex _ _CASTING_PUNCTUAL_LIGHT_SHADOW

            #include "Packages/com.unity.render-pipelines.universal/ShaderLibrary/Shadows.hlsl"

            float3 _LightDirection;
            float3 _LightPosition;

            struct ShadowAttributes
            {
                float4 positionOS : POSITION;
                float3 normalOS : NORMAL;
                UNITY_VERTEX_INPUT_INSTANCE_ID
            };

            float4 ShadowVert(ShadowAttributes v) : SV_POSITION
            {
                UNITY_SETUP_INSTANCE_ID(v);
                float3 positionWS = TransformObjectToWorld(v.positionOS.xyz);
                float3 normalWS = TransformObjectToWorldNormal(v.normalOS);
            #if defined(_CASTING_PUNCTUAL_LIGHT_SHADOW)
                float3 lightDir = normalize(_LightPosition - positionWS);
            #else
                float3 lightDir = _LightDirection;
            #endif
                float4 positionCS = TransformWorldToHClip(ApplyShadowBias(positionWS, normalWS, lightDir));
            #if UNITY_REVERSED_Z
                positionCS.z = min(positionCS.z, UNITY_NEAR_CLIP_VALUE);
            #else
                positionCS.z = max(positionCS.z, UNITY_NEAR_CLIP_VALUE);
            #endif
                return positionCS;
            }

            half4 ShadowFrag() : SV_Target { return 0; }
            ENDHLSL
        }

        Pass
        {
            Name "DepthOnly"
            Tags { "LightMode" = "DepthOnly" }
            ZWrite On
            ColorMask R

            HLSLPROGRAM
            #pragma target 3.5
            #pragma vertex DepthVert
            #pragma fragment DepthFrag
            #pragma multi_compile_instancing

            struct DepthAttributes
            {
                float4 positionOS : POSITION;
                UNITY_VERTEX_INPUT_INSTANCE_ID
            };

            float4 DepthVert(DepthAttributes v) : SV_POSITION
            {
                UNITY_SETUP_INSTANCE_ID(v);
                return TransformObjectToHClip(v.positionOS.xyz);
            }

            half4 DepthFrag() : SV_Target { return 0; }
            ENDHLSL
        }

        Pass
        {
            Name "DepthNormals"
            Tags { "LightMode" = "DepthNormals" }
            ZWrite On

            HLSLPROGRAM
            #pragma target 3.5
            #pragma vertex NormalsVert
            #pragma fragment NormalsFrag
            #pragma multi_compile_instancing

            struct NormalsAttributes
            {
                float4 positionOS : POSITION;
                float3 normalOS : NORMAL;
                UNITY_VERTEX_INPUT_INSTANCE_ID
            };

            struct NormalsVaryings
            {
                float4 positionCS : SV_POSITION;
                float3 normalWS : TEXCOORD0;
            };

            NormalsVaryings NormalsVert(NormalsAttributes v)
            {
                NormalsVaryings o;
                UNITY_SETUP_INSTANCE_ID(v);
                o.positionCS = TransformObjectToHClip(v.positionOS.xyz);
                o.normalWS = TransformObjectToWorldNormal(v.normalOS);
                return o;
            }

            half4 NormalsFrag(NormalsVaryings i) : SV_Target
            {
                return half4(normalize(i.normalWS), 0.0);
            }
            ENDHLSL
        }
    
        Pass
        {
            Name "Meta"
            Tags { "LightMode" = "Meta" }
            Cull Off

            HLSLPROGRAM
            #pragma target 3.5
            #pragma vertex MetaVert
            #pragma fragment MetaFrag
            #include "Packages/com.unity.render-pipelines.universal/ShaderLibrary/MetaInput.hlsl"

            TEXTURE2D(_MacroAlbedo); SAMPLER(sampler_MacroAlbedo);

            struct MetaAttributes
            {
                float4 positionOS : POSITION;
                float3 normalOS : NORMAL;
                float2 uv0 : TEXCOORD0;
                float2 uv1 : TEXCOORD1;
                float2 uv2 : TEXCOORD2;
            };

            struct MetaVaryings
            {
                float4 positionCS : SV_POSITION;
                float3 positionWS : TEXCOORD0;
            };

            MetaVaryings MetaVert(MetaAttributes v)
            {
                MetaVaryings o;
                o.positionCS = UnityMetaVertexPosition(v.positionOS.xyz, v.uv1, v.uv2);
                o.positionWS = TransformObjectToWorld(v.positionOS.xyz);
                return o;
            }

            half4 MetaFrag(MetaVaryings i) : SV_Target
            {
                MetaInput mi = (MetaInput)0;
                float3 pm = i.positionWS / max(_MacroTile, 1e-3);
                mi.Albedo = SAMPLE_TEXTURE2D(_MacroAlbedo, sampler_MacroAlbedo, pm.xz).rgb * _Brightness * _BaseColor.rgb;
                return UnityMetaFragment(mi);
            }
            ENDHLSL
        }
    }
}
