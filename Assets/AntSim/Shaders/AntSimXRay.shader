// Röntgen-Ansicht (URP): die gegrabenen Hohlräume als leuchtende, durchscheinende Hülle.
//
// Wie ein Röntgenbild: Wände, auf die man schräg schaut (Ränder der Gänge), leuchten stärker als Wände, auf
// die man gerade schaut. Dadurch sieht man die Form jedes Gangs als Röhre und kann durch alle Schichten
// hindurchsehen. Additiv gemischt, ohne Tiefenschreiben: die Reihenfolge spielt keine Rolle, Ameisen und
// Brut (normal gezeichnet) bleiben dahinter und darin sichtbar.
// Farbe = Tiefe unter der ursprünglichen Erdoberfläche (UV0.x in cm): flach bernsteinfarben, tief blau.
Shader "AntSim/XRay"
{
    Properties
    {
        _ShallowColor("Farbe flach", Color) = (1.0, 0.62, 0.22, 1)
        _MidColor("Farbe mittel", Color) = (0.35, 0.85, 0.75, 1)
        _DeepColor("Farbe tief", Color) = (0.25, 0.45, 1.0, 1)
        _DepthRange("Tiefe für 'tief' (cm)", Float) = 10
        _Intensity("Helligkeit", Range(0, 3)) = 0.75
        _Fill("Grundleuchten der Wände", Range(0, 1)) = 0.12
        _RimPower("Kanten-Schärfe", Range(0.5, 8)) = 2.2
    }

    SubShader
    {
        Tags { "RenderType" = "Transparent" "Queue" = "Transparent" "RenderPipeline" = "UniversalPipeline" "IgnoreProjector" = "True" }

        Pass
        {
            Name "XRay"
            Tags { "LightMode" = "UniversalForward" }
            Blend One One
            ZWrite Off
            ZTest LEqual
            Cull Off

            HLSLPROGRAM
            #pragma vertex vert
            #pragma fragment frag
            #include "Packages/com.unity.render-pipelines.universal/ShaderLibrary/Core.hlsl"

            CBUFFER_START(UnityPerMaterial)
                half4 _ShallowColor;
                half4 _MidColor;
                half4 _DeepColor;
                float _DepthRange;
                half _Intensity;
                half _Fill;
                half _RimPower;
            CBUFFER_END

            struct Attributes
            {
                float4 positionOS : POSITION;
                float3 normalOS : NORMAL;
                float2 uv : TEXCOORD0;
            };

            struct Varyings
            {
                float4 positionCS : SV_POSITION;
                float3 normalWS : TEXCOORD0;
                float3 viewWS : TEXCOORD1;
                float depthCm : TEXCOORD2;
            };

            Varyings vert(Attributes v)
            {
                Varyings o;
                float3 posWS = TransformObjectToWorld(v.positionOS.xyz);
                o.positionCS = TransformWorldToHClip(posWS);
                o.normalWS = TransformObjectToWorldNormal(v.normalOS);
                o.viewWS = GetWorldSpaceViewDir(posWS);
                o.depthCm = v.uv.x;
                return o;
            }

            half4 frag(Varyings i) : SV_Target
            {
                float3 n = normalize(i.normalWS);
                float3 vdir = normalize(i.viewWS);
                half facing = abs(dot(n, vdir));
                half rim = pow(saturate(1.0h - facing), _RimPower);
                half t = saturate(i.depthCm / max(_DepthRange, 0.01));
                half3 col = t < 0.5h ? lerp(_ShallowColor.rgb, _MidColor.rgb, t * 2.0h)
                                     : lerp(_MidColor.rgb, _DeepColor.rgb, t * 2.0h - 1.0h);
                // Boden der Kammern (Normale nach unten = Boden unter dem Hohlraum) etwas heller: zeigt "unten".
                half floorHint = saturate(-n.y) * 0.08h;
                half a = (_Fill + rim + floorHint) * _Intensity;
                return half4(col * a, 1.0h);
            }
            ENDHLSL
        }
    }
    FallBack Off
}
