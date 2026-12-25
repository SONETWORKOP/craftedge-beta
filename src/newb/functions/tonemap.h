#ifndef TONEMAP_H
#define TONEMAP_H

#include "utils.h"

vec3 colorCorrection(vec3 col) {
  #ifdef NL_EXPOSURE
    col *= NL_EXPOSURE;
  #endif

  // ref - https://64.github.io/tonemapping/
  #if NL_TONEMAP_TYPE == 3
    // extended reinhard tonemap
    const float whiteScale = 0.063;
    col = col*(1.0+col*whiteScale)/(1.0+col);
  #elif NL_TONEMAP_TYPE == 4
    // aces tonemap
    const float a = 1.04;
    const float b = 0.03;
    const float c = 0.93;
    const float d = 0.56;
    const float e = 0.14;
    col *= 0.85;
    col = clamp((col*(a*col + b)) / (col*(c*col + d) + e), 0.0, 1.0);
  #elif NL_TONEMAP_TYPE == 5
    // hspe aces tonemap
    const float a = 2.51;
    const float b = 0.03;
    const float c = 2.43;
    const float d = 0.59;
    const float e = 0.14;
    col = clamp((col*(a*col + b)) / (col*(c*col + d) + e), 0.0, 1.0);
  #elif NL_TONEMAP_TYPE == 6
    // hspe filmic tonemap
    col *= 1.4;
    col = (col*(2.5*col + 0.1)) / (col*(2.52*col) + 0.9) - 0.1;
    col = max(col, 0.0);
  #elif NL_TONEMAP_TYPE == 2
    // simple reinhard tonemap
    col = col/(1.0+col);
  #elif NL_TONEMAP_TYPE == 1
    // exponential tonemap
    col = 1.0-exp(-col*0.8);
  #endif

  // gamma correction
  col = pow(col, vec3_splat(1.0/NL_GAMMA));

  #ifdef NL_SATURATION
    col = mix(vec3_splat(luminance(col)), col, NL_SATURATION);
  #endif

  #ifdef NL_TINT
    col *= mix(NL_TINT_LOW, NL_TINT_HIGH, col);
  #endif

  return col;
}

// day-only vivid grade helper (dayFactor 1 = din, 0 = raat)
vec3 colorCorrectionDay(vec3 col, float dayFactor) {
  #ifdef NL_EXPOSURE
    col *= mix(1.0, NL_EXPOSURE, smoothstep(0.0, 0.4, dayFactor));
  #endif
  col = colorCorrection(col);
  #ifdef NL_SATURATION
    float lumD = dot(col, vec3(0.299, 0.587, 0.114));
    float satDay = mix(1.0, NL_SATURATION, smoothstep(0.0, 0.4, dayFactor));
    col = mix(vec3_splat(lumD), col, satDay);
    float lumC = dot(col, vec3(0.299, 0.587, 0.114));
    float contrastDay = mix(1.0, max(1.0 - (lumC - 0.18) * 0.35, 0.0), smoothstep(0.0, 0.4, dayFactor) * 0.25);
    col *= contrastDay;
  #endif
  return col;
}

// inv used in fogcolor for nether
vec3 colorCorrectionInv(vec3 col) {
  #ifdef NL_TINT
    col /= mix(NL_TINT_LOW, NL_TINT_HIGH, col); // not accurate inverse
  #endif

  #ifdef NL_SATURATION
    col = mix(vec3_splat(dot(col,vec3(0.21, 0.71, 0.08))), col, 1.0/NL_SATURATION);
  #endif

  // incomplete
  // extended reinhard only
  float ws = 0.7966;
  col = pow(col, vec3_splat(NL_GAMMA));
  col = col*(ws + col)/(ws + col*(1.0 - ws));

  #ifdef NL_EXPOSURE
    col /= NL_EXPOSURE;
  #endif

  return col;
}

#endif
