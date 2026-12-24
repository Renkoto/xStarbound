#version 140

uniform vec2 screenSize;
uniform vec2 lightMapSize;
uniform vec2 lightMapScale;
uniform vec2 lightMapOffset;

in vec2 vertexPosition;

out vec2 fragmentUv;
out vec2 fragmentLightMapCoordinate;

void main() {
  fragmentUv = vertexPosition * 0.5 + 0.5;
  // Same light map coordinates as world.vert uses for this screen position.
  vec2 screenPosition = fragmentUv * screenSize;
  fragmentLightMapCoordinate = (screenPosition / lightMapScale) - lightMapOffset * lightMapSize / screenSize;
  gl_Position = vec4(vertexPosition, 0.0, 1.0);
}
