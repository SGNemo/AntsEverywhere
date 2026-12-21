// Sand als Masse statt aufgeklebter Textur (URP).
//
// Die Körner werden nicht als Bild auf die Oberfläche gelegt, sondern für jeden Punkt im Raum
// berechnet ("3D-Textur"): Jede Stelle im Erdblock hat ihr eigenes Korn, egal wie die Oberfläche
// liegt. Dadurch gibt es keine Nähte, kein Verziehen an schrägen Wänden und kein Kachelmuster –
// ein Gang sieht aus, als wäre er in einen Sandblock gegraben.
//
//  - Körner 0,1–0,3 mm (3D-Voronoi), meist Quarz, dazu Feldspat, dunkle Minerale, Eisenflecken
//  - jedes Korn wird wie ein kleines Kügelchen beleuchtet (echtes Licht, echte Schatten)
//  - großflächige, weiche Flecken (Sand ist nie ganz gleichmäßig)
//  - weit weg (Korn kleiner als ein Bildpunkt) wird zur mittleren Farbe übergeblendet: kein Flimmern
Shader "AntSim/Sand"
{
    Properties
    {
        _BaseColor("Farbe", Color) = (0.55, 0.42, 0.30, 1)
        _Smoothness("Glanz (nass)", Range(0, 1)) = 0.1
        _Brightness("Helligkeit", Range(0, 2)) = 0.62
        _GrainSize("Korngröße (cm)", Float) = 0.018
        _GrainContrast("Korn-Kontrast", Range(0, 1)) = 0.6
        _PoreDarkness("Poren dunkel", Range(0, 1)) = 0.35
        _GrainBump("Korn-Relief", Range(0, 2)) = 0.7
        _MacroScale("Fleckengröße (cm)", Float) = 0.6
        _MacroStrength("Flecken", Range(0, 1)) = 0.14
    }

    SubShader
    {
        Tags { "RenderType" = "Opaque" "RenderPipeline" = "UniversalPipeline" "Queue" = "Geometry" }

        HLSLINCLUDE
        #include "Packages/com.unity.render-pipelines.universal/ShaderLibrary/Core.hlsl"

        CBUFFER_START(UnityPerMaterial)
            half4 _BaseColor;
            half _Smoothness;
            half _Brightness;
            float _GrainSize;
            half _GrainContrast;
            half _PoreDarkness;
            half _GrainBump;
            float _MacroScale;
            half _MacroStrength;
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
            #pragma multi_compile _ _MAIN_LIGHT_SHADOWS _MAIN_LIGHT_SHADOWS_CASCADE
            #pragma multi_compile_fragment _ _SHADOWS_SOFT _SHADOWS_SOFT_LOW _SHADOWS_SOFT_MEDIUM _SHADOWS_SOFT_HIGH
            #pragma multi_compile_fog
            #pragma multi_compile_instancing

            #include "Packages/com.unity.render-pipelines.universal/ShaderLibrary/Lighting.hlsl"

            struct Attributes
            {
                float4 positionOS : POSITION;
                float3 normalOS : NORMAL;
                UNITY_VERTEX_INPUT_INSTANCE_ID
            };

            struct Varyings
            {
                float4 positionCS : SV_POSITION;
                float3 positionWS : TEXCOORD0;
                float3 normalWS : TEXCOORD1;
                float fogFactor : TEXCOORD2;
                UNITY_VERTEX_INPUT_INSTANCE_ID
            };

            // Zufallswerte je Gitterpunkt (ohne Textur, nach D. Hoskins "Hash without Sine")
            float3 Hash33(float3 p)
            {
                p = frac(p * float3(0.1031, 0.1030, 0.0973));
                p += dot(p, p.yxz + 33.33);
                return frac((p.xxy + p.yxx) * p.zyx);
            }

            float Hash13(float3 p)
            {
                p = frac(p * 0.1031);
                p += dot(p, p.zyx + 31.32);
                return frac((p.x + p.y) * p.z);
            }

            float ValueNoise(float3 p)
            {
                float3 i = floor(p);
                float3 f = p - i;
                f = f * f * (3.0 - 2.0 * f);
                float a = lerp(Hash13(i), Hash13(i + float3(1, 0, 0)), f.x);
                float b = lerp(Hash13(i + float3(0, 1, 0)), Hash13(i + float3(1, 1, 0)), f.x);
                float c = lerp(Hash13(i + float3(0, 0, 1)), Hash13(i + float3(1, 0, 1)), f.x);
                float d = lerp(Hash13(i + float3(0, 1, 1)), Hash13(i + float3(1, 1, 1)), f.x);
                return lerp(lerp(a, b, f.y), lerp(c, d, f.y), f.z);
            }

            // Nächstes und zweitnächstes Korn um p (in Korn-Einheiten).
            // toCenter = Richtung vom Kornmittelpunkt zu p, id = Zufallswerte des Korns.
            void Grains(float3 p, out float f1, out float f2, out float3 toCenter, out float3 id)
            {
                float3 ip = floor(p);
                float3 fp = p - ip;
                f1 = 8.0; f2 = 8.0;
                toCenter = float3(0, 0, 0);
                id = float3(0, 0, 0);
                [unroll] for (int z = -1; z <= 1; z++)
                [unroll] for (int y = -1; y <= 1; y++)
                [unroll] for (int x = -1; x <= 1; x++)
                {
                    float3 o = float3(x, y, z);
                    float3 h = Hash33(ip + o);
                    // Korngröße schwankt: Gewicht verschiebt die Grenzen (große und kleine Körner)
                    float w = 0.25 * h.z;
                    float3 r = fp - (o + 0.15 + 0.7 * h);
                    float d = dot(r, r) - w * w;
                    if (d < f1) { f2 = f1; f1 = d; toCenter = r; id = h; }
                    else if (d < f2) { f2 = d; }
                }
            }

            half3 Mineral(float pick)
            {
                if (pick < 0.68) return half3(1.00, 0.97, 0.91);  // Quarz
                if (pick < 0.85) return half3(1.00, 0.88, 0.78);  // Feldspat
                if (pick < 0.94) return half3(0.60, 0.56, 0.53);  // dunkle Minerale
                return half3(0.96, 0.78, 0.62);                   // Eisenoxid-Überzug
            }

            Varyings SandVert(Attributes v)
            {
                Varyings o = (Varyings)0;
                UNITY_SETUP_INSTANCE_ID(v);
                UNITY_TRANSFER_INSTANCE_ID(v, o);
                VertexPositionInputs pos = GetVertexPositionInputs(v.positionOS.xyz);
                o.positionCS = pos.positionCS;
                o.positionWS = pos.positionWS;
                o.normalWS = TransformObjectToWorldNormal(v.normalOS);
                o.fogFactor = ComputeFogFactor(pos.positionCS.z);
                return o;
            }

            half4 SandFrag(Varyings i) : SV_Target
            {
                UNITY_SETUP_INSTANCE_ID(i);
                float3 n = normalize(i.normalWS);
                float3 p = i.positionWS / max(_GrainSize, 1e-4);

                // Wie viele Körner fallen auf einen Bildpunkt? Ab etwa einem Korn pro Pixel ausblenden.
                float perPixel = length(fwidth(p));
                half detail = (half)saturate(1.6 - perPixel);

                float f1, f2;
                float3 toCenter, id;
                Grains(p, f1, f2, toCenter, id);

                // Farbe des Korns, Poren zwischen den Körnern etwas dunkler
                half3 grain = Mineral(id.x) * (half)(0.82 + 0.36 * id.y);
                half gap = (half)smoothstep(0.0, 0.18, f2 - f1);
                grain *= (half)(1.0 - _PoreDarkness * (1.0 - gap));
                half3 grainTint = lerp(half3(0.93, 0.92, 0.90), grain, _GrainContrast * detail);

                // weiche Flecken im Sand (zwei Größen)
                float3 mp = i.positionWS / max(_MacroScale, 1e-4);
                float macro = 0.65 * ValueNoise(mp) + 0.35 * ValueNoise(mp * 3.7 + 11.3);
                half mottling = (half)(1.0 + _MacroStrength * (macro - 0.5) * 2.0);

                half3 albedo = _BaseColor.rgb * _Brightness * grainTint * mottling;

                // Jedes Korn als kleine Kuppel beleuchten: Normale kippt zum Rand des Korns hin.
                float3 side = toCenter - n * dot(toCenter, n);
                float3 nb = normalize(n + side * (_GrainBump * detail * 1.6));

                float4 shadowCoord = TransformWorldToShadowCoord(i.positionWS);
                Light light = GetMainLight(shadowCoord);
                half atten = light.shadowAttenuation * light.distanceAttenuation;
                half ndl = saturate(dot(nb, light.direction));
                // in Poren kommt weniger Licht hin
                half occlusion = lerp(1.0h, (half)(0.55 + 0.45 * gap), detail);

                half3 ambient = SampleSH(nb) * occlusion;
                half3 color = albedo * (ambient + light.color * (ndl * atten));

                // nasser Sand glänzt leicht
                float3 viewDir = GetWorldSpaceNormalizeViewDir(i.positionWS);
                float3 h = normalize(light.direction + viewDir);
                half specPower = (half)exp2(2.0 + 9.0 * _Smoothness);
                half spec = (half)pow(saturate(dot(nb, h)), specPower) * _Smoothness * 0.6h;
                color += light.color * (spec * atten);

                color = MixFog(color, i.fogFactor);
                return half4(color, 1.0h);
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
    }
}
