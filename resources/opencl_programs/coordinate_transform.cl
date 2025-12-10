/*
 * OpenCL kernel for transforming WKB coordinates to screen space
 * Used by QGIS vector layer GPU acceleration
 */

// Matrix multiplication helper
float4 matrixMultiply(const float16 matrix, const float4 vector) {
    float4 result;
    result.x = matrix.s0*vector.x + matrix.s1*vector.y + matrix.s2*vector.z + matrix.s3*vector.w;
    result.y = matrix.s4*vector.x + matrix.s5*vector.y + matrix.s6*vector.z + matrix.s7*vector.w;
    result.z = matrix.s8*vector.x + matrix.s9*vector.y + matrix.sa*vector.z + matrix.sb*vector.w;
    result.w = matrix.sc*vector.x + matrix.sd*vector.y + matrix.se*vector.z + matrix.sf*vector.w;
    return result;
}

/*
 * Kernel to transform input coordinates (world space) to output vertices (screen space)
 * inputPoints: Array of float2 (x,y) input coordinates
 * transformMatrix: 4x4 transformation matrix (16 floats)
 * outputVertices: Array of float3 (x,y,z) output screen coordinates
 * zCoordinate: Z value to use for 3D vertices
 * vertexCount: Total number of vertices to process
 */
__kernel void transformCoordinates(__global float2 *inputPoints,
                                  __global float16 *transformMatrix,
                                  __global float3 *outputVertices,
                                  float zCoordinate,
                                  unsigned int vertexCount)
{
    unsigned int gid = get_global_id(0);

    if (gid >= vertexCount) {
        return;
    }

    // Get input point
    float2 inputPoint = inputPoints[gid];

    // Create 4D vector for transformation (x, y, z, 1.0)
    float4 worldPos = (float4)(inputPoint.x, inputPoint.y, zCoordinate, 1.0f);

    // Apply transformation matrix
    float4 screenPos = matrixMultiply(*transformMatrix, worldPos);

    // Perspective divide and convert to screen coordinates
    if (screenPos.w != 0.0f) {
        screenPos.x /= screenPos.w;
        screenPos.y /= screenPos.w;
        screenPos.z /= screenPos.w;
    }

    // Store output vertex (x, y, z)
    outputVertices[gid] = (float3)(screenPos.x, screenPos.y, screenPos.z);
}
