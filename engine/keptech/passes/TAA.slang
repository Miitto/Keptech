import keptech;

Texture2D<float4> historyFrame;
Texture2D<float4> newFrame;
Texture2D<float4> velocityFrame;

//Partial TAA implementation.
// 


// Gets the colour of the history sample. Gets the sample from the previous frame, then clamps it to the surrounding pixels.
// Helps prevent jitter and ghosting.
float4 generateHistoryColour(float2 prevTexCoord, float2 currentTexCoord, float2 texelSize, inout float clampMultipler) {
    // Using min and max to clamp the colour to the surrounding pixels.
    // Taking inspiration from https://www.elopezr.com/temporal-aa-and-the-quest-for-the-holy-trail/
    float4 prevColour = historyFrame.Sample(prevTexCoord);
    float4 minColour = float4(9999);
    float4 maxColour = float4(-9999);

    for (int x = -1; x <= 1; x++) {
        for (int y = -1; y <= 1; y++) {
            float4 colour = newFrame.Sample(currentTexCoord + float2(x, y) * texelSize);
            minColour = min(minColour, colour);
            maxColour = max(maxColour, colour);
            // if (colour.equals(minColour) || colour.equals(maxColour)) {
            //   clampMultipler *= 0.5;
            //}
        }
    }
    float3 clampedColour = clamp(prevColour, minColour, maxColour).rgb;
    if (clampedColour.equals(minColour.rgb) || clampedColour.equals(maxColour.rgb)) {
        clampMultipler *= 0.25;
    }
    return float4(clampedColour, prevColour.a);
}

[shader("vertex")]
[cull(kt::CullMode::None)]
kt::PosUv vert(uint vid: SV_VertexID) { return kt::fullscreenTri(vid); }

[shader("pixel")]]
float4 frag(kt::PosUv input) : SV_Target {

    uint width, height;
    newFrame.GetDimensions(width, height);

    let invWidth = 1.0 / float(width);
    let invHeight = 1.0 / float(height);

    let texelSize = float2(invWidth, invHeight);
    let currentTexCoord = input.uv;
    let prevTexCoord = currentTexCoord - velocityFrame.Sample(currentTexCoord).xy;
    float clampMultipler = 1.0;
    float4 newColour = newFrame.Sample(currentTexCoord);
    float4 historyColour = generateHistoryColour(prevTexCoord, currentTexCoord, texelSize, clampMultipler);

    float alpha = 0.1;
    alpha *= clampMultipler;
    colour = alpha * newColour + (1.0 - alpha) * historyColour;
    return colour;

}