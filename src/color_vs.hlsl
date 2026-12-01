struct VS_IN
{
    float4 position : POSITION0;
    float4 color : COLOR0;
    float2 texcoord : TEXCOORD0;
};
struct VS_OUT
{
    float4 position : POSITION0;
    float4 color : COLOR0;
    float2 texcoord : TEXCOORD0;
};
VS_OUT main(VS_IN input)
{
    VS_OUT output;
    output.position = input.position;
    output.color = input.color;
    output.texcoord = input.texcoord;
    return output;
}
