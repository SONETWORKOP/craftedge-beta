#ifndef SKY_H
#define SKY_H

#include "detection.h"
#include "noise.h"
#include "yss_port.h"
#include "naresh_sky.h"

struct nl_skycolor {
  vec3 zenith;
  vec3 upper;
  vec3 horizon;
  vec3 horizonEdge;
};

// rainbow spectrum
vec3 spectrum(float x) {
  vec3 s = vec3(x-0.5, x, x+0.5);
  s = smoothstep(1.0,0.0,abs(s));
  return s*s;
}

vec3 getUnderwaterCol(vec3 FOG_COLOR) {
  return 2.0*NL_UNDERWATER_TINT*FOG_COLOR*FOG_COLOR;
}

vec3 getEndZenithCol() {
  return NL_END_ZENITH_COL;
}

vec3 getEndHorizonCol() {
  return NL_END_HORIZON_COL;
}

nl_skycolor nlEndSkyColors(nl_environment env) {
  nl_skycolor s;
  s.zenith = getEndZenithCol();
  s.horizon = getEndHorizonCol();
  s.horizonEdge = s.horizon;
  s.upper = mix(s.zenith, s.horizon, 0.5);
  return s;
}

// hspe time
void nlHspeTime(nl_environment env, out float night, out float dusk) {
  night = smoothstep(0.1, -0.2, env.dayFactor);
  dusk = 1.0 - smoothstep(0.0, 0.4, abs(env.dayFactor));
  dusk *= 1.0 - env.rainFactor;
}

// hspe color to linear space
vec3 nlHspeLin(vec3 c) {
  return c*c;
}

// hspe sky colors
nl_skycolor nlHspeSkyColors(nl_environment env) {
  float night, dusk;
  nlHspeTime(env, night, dusk);
  float wet = env.rainFactor;

  nl_skycolor s;
  s.horizonEdge = mix(mix(mix(NL_HSPE_DAY_EDGE, NL_HSPE_NIGHT_EDGE, night), NL_HSPE_DUSK_EDGE, dusk), mix(NL_HSPE_DRAIN_EDGE, NL_HSPE_NRAIN_EDGE, night), wet);
  s.horizon = mix(mix(mix(NL_HSPE_DAY_HORIZON, NL_HSPE_NIGHT_HORIZON, night), NL_HSPE_DUSK_HORIZON, dusk), mix(NL_HSPE_DRAIN_HORIZON, NL_HSPE_NRAIN_HORIZON, night), wet);
  s.zenith = mix(mix(mix(NL_HSPE_DAY_ZENITH, NL_HSPE_NIGHT_ZENITH, night), NL_HSPE_DUSK_ZENITH, dusk), mix(NL_HSPE_DRAIN_ZENITH, NL_HSPE_NRAIN_ZENITH, night), wet);

  s.horizonEdge = nlHspeLin(s.horizonEdge);
  s.horizon = nlHspeLin(s.horizon);
  s.zenith = nlHspeLin(s.zenith);
  s.upper = mix(s.zenith, s.horizon, 0.5);
  return s;
}

// hspe light colors (light, shadow, torch)
void nlHspeLightColors(nl_environment env, float skyExposure, out vec3 light, out vec3 shadow, out vec3 torch) {
  float night, dusk;
  nlHspeTime(env, night, dusk);
  float wet = env.rainFactor;

  light = mix(mix(mix(NL_HSPE_LIGHT_DAY, NL_HSPE_LIGHT_NIGHT, night), NL_HSPE_LIGHT_DUSK, dusk), mix(NL_HSPE_LIGHT_DRAIN, NL_HSPE_LIGHT_NRAIN, night), wet);
  shadow = mix(mix(mix(NL_HSPE_SHADOW_DAY, NL_HSPE_SHADOW_NIGHT, night), NL_HSPE_SHADOW_DUSK, dusk), mix(NL_HSPE_SHADOW_DRAIN, NL_HSPE_SHADOW_NRAIN, night), wet);
  shadow = mix(shadow, NL_HSPE_SHADOW_CAVE, 1.0 - skyExposure*skyExposure);

  float cave = 1.0 - skyExposure*skyExposure*skyExposure;
  torch = mix(mix(NL_HSPE_TORCH_DAY, NL_HSPE_TORCH_NIGHT, night), NL_HSPE_TORCH_CAVE, cave);

  light = nlHspeLin(light);
  shadow = nlHspeLin(shadow);
  torch = nlHspeLin(torch);
}

float nlBiomeFogWeight(vec3 fogCol, vec3 tag, float radius) {
  float peak = max(max(fogCol.r, fogCol.g), fogCol.b);
  vec3 chroma = fogCol / max(peak, 1e-4);
  return step(0.02, peak) * saturate(1.0 - distance(chroma, tag)/radius);
}

vec3 nlBiomeFogTint(vec3 fogCol, float edge) {
  float peak = max(max(fogCol.r, fogCol.g), fogCol.b);
  vec3 chroma = fogCol / max(peak, 1e-4);
  vec3 tint = chroma*chroma*NL_BIOME_FOG_HORIZON_GAIN + vec3_splat(NL_BIOME_FOG_HORIZON_FLOOR);
  tint = mix(tint, tint*NL_BIOME_FOG_EDGE_GAIN + vec3_splat(NL_BIOME_FOG_EDGE_FLOOR), edge);
  return tint;
}

nl_skycolor nlApplyBiomeHorizon(nl_skycolor s, nl_environment env) {
  if (env.nether || env.underwater) return s;
  float peak = max(max(env.fogCol.r, env.fogCol.g), env.fogCol.b);
  float desert = max(nlBiomeFogWeight(env.fogCol, NL_DESERT_FOG_TAG, 0.03), nlBiomeFogWeight(env.fogCol, NL_DESERT_FOG_TAG_LINEAR, 0.03));
  float desertMask = desert * NL_DESERT_HORIZON_MIX;
  vec3 chroma = env.fogCol / max(peak, 1e-4);
  float taiga = max(nlBiomeFogWeight(env.fogCol, NL_TAIGA_FOG_TAG, 0.03), nlBiomeFogWeight(env.fogCol, NL_TAIGA_FOG_TAG_LINEAR, 0.03));
  taiga *= smoothstep(0.04, 0.10, chroma.b - chroma.r);
  taiga *= smoothstep(0.01, 0.05, chroma.g - chroma.r);
  taiga *= 1.0 - smoothstep(0.80, 0.95, peak);
  float taigaMask = taiga * NL_TAIGA_HORIZON_MIX;
  float coldTaiga = max(nlBiomeFogWeight(env.fogCol, NL_COLD_TAIGA_FOG_TAG, 0.03), nlBiomeFogWeight(env.fogCol, NL_COLD_TAIGA_FOG_TAG_LINEAR, 0.03));
  coldTaiga *= smoothstep(0.04, 0.10, chroma.b - chroma.r);
  coldTaiga *= smoothstep(0.01, 0.05, chroma.g - chroma.r);
  coldTaiga *= 1.0 - smoothstep(0.80, 0.95, peak);
  float coldTaigaMask = coldTaiga * NL_COLD_TAIGA_HORIZON_MIX;
  float cherry = max(nlBiomeFogWeight(env.fogCol, NL_CHERRY_FOG_TAG, 0.035), nlBiomeFogWeight(env.fogCol, NL_CHERRY_FOG_TAG_LINEAR, 0.035));
  cherry *= smoothstep(0.04, 0.12, chroma.r - chroma.b);
  float cherryMask = cherry * NL_CHERRY_HORIZON_MIX;
  float customMask = max(max(desertMask, taigaMask), max(coldTaigaMask, cherryMask));
  float genericMask = (1.0 - saturate(customMask)) * NL_BIOME_FOG_HORIZON_MIX;
  s.horizon = mix(s.horizon, nlBiomeFogTint(env.fogCol, 0.0), genericMask);
  s.horizonEdge = mix(s.horizonEdge, nlBiomeFogTint(env.fogCol, 1.0), genericMask);
  s.horizon = mix(s.horizon, NL_DESERT_HORIZON_COL, desertMask);
  s.horizonEdge = mix(s.horizonEdge, NL_DESERT_HORIZON_EDGE_COL, desertMask);
  s.horizon = mix(s.horizon, NL_TAIGA_HORIZON_COL, taigaMask);
  s.horizonEdge = mix(s.horizonEdge, NL_TAIGA_HORIZON_EDGE_COL, taigaMask);
  s.horizon = mix(s.horizon, NL_COLD_TAIGA_HORIZON_COL, coldTaigaMask);
  s.horizonEdge = mix(s.horizonEdge, NL_COLD_TAIGA_HORIZON_EDGE_COL, coldTaigaMask);
  s.horizon = mix(s.horizon, NL_CHERRY_HORIZON_COL, cherryMask);
  s.horizonEdge = mix(s.horizonEdge, NL_CHERRY_HORIZON_EDGE_COL, cherryMask);
  s.upper = mix(s.zenith, s.horizon, 0.5);
  return s;
}

nl_skycolor nlOverworldSkyColors(nl_environment env) {
  nl_skycolor s;
  float zh, hh;
  #ifdef NL_HSPE_SKY
  s = nlHspeSkyColors(env);
  zh = dot(s.zenith, vec3_splat(0.33));
  hh = dot(s.horizon, vec3_splat(0.33));
  #else
  float f = 1.0 + 2.0*(1.0-max(-env.dayFactor, 0.0));
  float nightFactor = step(env.dayFactor, 0.0);
  s.zenith = mix(NL_DAY_ZENITH_COL, NL_NIGHT_ZENITH_COL*f, nightFactor);
  s.horizon = mix(NL_DAY_HORIZON_COL, NL_NIGHT_HORIZON_COL*f, nightFactor);
  s.horizonEdge = mix(NL_DAY_EDGE_COL, NL_NIGHT_EDGE_COL*f, nightFactor);

  float dawnFactor = 1.0-env.dayFactor*env.dayFactor;
  dawnFactor *= dawnFactor*dawnFactor;
  dawnFactor *= mix(1.0, dawnFactor*dawnFactor, nightFactor);
  s.zenith = mix(s.zenith, NL_DAWN_ZENITH_COL, dawnFactor);
  s.horizon = mix(s.horizon, NL_DAWN_HORIZON_COL, dawnFactor);
  s.horizonEdge = mix(s.horizonEdge, NL_DAWN_EDGE_COL, dawnFactor);

  zh = dot(s.zenith, vec3_splat(0.33));
  hh = dot(s.horizon, vec3_splat(0.33));
  float rainMix = env.rainFactor*NL_SKY_RAIN_MIX_FACTOR;
  s.zenith = mix(s.zenith, NL_RAIN_ZENITH_COL*zh, rainMix);
  s.horizon = mix(s.horizon, NL_RAIN_HORIZON_COL*hh, rainMix);
  s.horizonEdge = mix(s.horizonEdge, s.horizon, env.rainFactor);
  #endif
  s.upper = mix(s.zenith, s.horizon, 0.5);

  // Fixed YSS sky accents: noon palette and sunrise/sunset horizon.
  #ifdef NL_SKY_ACCENTS
  if (!env.nether && !env.underwater) {
    float noon = smoothstep(0.35, 0.85, env.dayFactor);
    noon *= (1.0 - env.rainFactor) * NL_SKY_NOON_MIX;
    if (noon > 0.0001) {
      s.zenith = mix(s.zenith, nlYssToLinear(NL_SKY_NOON_ZENITH), noon);
      s.horizon = mix(s.horizon, nlYssToLinear(NL_SKY_NOON_HORIZON), noon);
      s.horizonEdge = mix(s.horizonEdge, nlYssToLinear(NL_SKY_NOON_EDGE), noon);
      s.upper = mix(s.zenith, s.horizon, 0.5);
    }

    float sunrise = (1.0 - smoothstep(0.0, 0.55, abs(env.dayFactor))) * (1.0 - env.sunsetSide);
    sunrise *= (1.0 - env.rainFactor) * NL_SKY_SUNRISE_MIX;
    if (sunrise > 0.0001) {
      s.zenith = mix(s.zenith, NL_SKY_SUNRISE_ZENITH, sunrise);
      s.horizon = mix(s.horizon, NL_SKY_SUNRISE_HORIZON, sunrise);
      s.horizonEdge = mix(s.horizonEdge, NL_SKY_SUNRISE_EDGE, sunrise);
      s.upper = mix(s.upper, NL_SKY_SUNRISE_UPPER, sunrise);
    }

    float sunset = (1.0 - smoothstep(0.0, 0.4, abs(env.dayFactor))) * env.sunsetSide;
    sunset *= (1.0 - env.rainFactor) * NL_SKY_SUNSET_MIX;
    if (sunset > 0.0001) {
      s.horizon = mix(s.horizon, nlYssToLinear(NL_SKY_SUNSET_HORIZON), sunset);
      s.horizonEdge = mix(s.horizonEdge, nlYssToLinear(NL_SKY_SUNSET_EDGE), sunset);
      s.upper = mix(s.zenith, s.horizon, 0.5);
    }
  }
  #endif

  if (env.underwater) {
    vec3 underwaterFog = env.fogCol*env.fogCol*NL_UNDERWATER_TINT;
    s.zenith = mix(NL_UNDERWATER_FOG_GAIN*underwaterFog, underwaterFog*zh, NL_UNDERWATER_FOG_MIX);
    s.horizon = mix(NL_UNDERWATER_FOG_GAIN*underwaterFog, underwaterFog*hh, NL_UNDERWATER_FOG_MIX);
    s.horizonEdge = s.horizon;
    s.upper = mix(s.zenith, s.horizon, 0.5);
  }

  return nlApplyBiomeHorizon(s, env);
}

vec3 nlSkyEdgeColor(nl_skycolor skyCol, float h) {
  float farF = clamp(1.0 - h, 0.0, 1.0);
  float skyline = clamp((0.325 - h)/0.325, 0.0, 1.0);
  skyline *= skyline;
  return mix(mix(skyCol.zenith, skyCol.horizon, farF), skyCol.horizonEdge, skyline);
}

vec3 nlSkyTransition(nl_skycolor skyCol, vec3 dir) {
  float y = clamp(dir.y, 0.0, 1.0);
  float farF = 1.0 - y;
  float skyline = clamp((0.325 - y)/0.325, 0.0, 1.0);
  skyline *= skyline;
  vec3 upperGrad = mix(skyCol.zenith, skyCol.upper, clamp(farF*2.0, 0.0, 1.0));
  vec3 lowerGrad = mix(skyCol.upper, skyCol.horizon, clamp(farF*2.0 - 1.0, 0.0, 1.0));
  vec3 baseGrad = mix(upperGrad, lowerGrad, step(0.5, farF));
  return mix(baseGrad, skyCol.horizonEdge, skyline);
}

nl_skycolor nlSkyColors(nl_environment env) {
  if (env.end) {
    return nlEndSkyColors(env);
  }
  return nlOverworldSkyColors(env);
}

vec3 renderOverworldSky(nl_skycolor skyCol, nl_environment env, vec3 viewDir, bool isSkyPlane) {
  float avy = abs(viewDir.y);
  float mask = 0.5 + (0.5*viewDir.y/(0.4 + avy));

  vec2 g = clamp(0.5 - 0.5*vec2(dot(env.sunDir, viewDir), dot(env.moonDir, viewDir)), 0.0, 1.0);
  vec2 g1 = 1.0-mix(sqrt(g), g, env.rainFactor);
  vec2 g2 = g1*g1;
  vec2 g4 = g2*g2;
  vec2 g8 = g4*g4;
  float mg8 = (g8.x+g8.y)*mask*(1.0-0.9*env.rainFactor);

  // hspe gradient
  #ifdef NL_HSPE_SKY
  vec3 sky = nlSkyTransition(skyCol, viewDir);
  sky *= 1.0 + NL_HSPE_SUN_GLOW*(2.0*mg8 + 7.0*mg8*mg8)*mask;

  if (!isSkyPlane) {
    float source = max(0.0, (mg8-0.22)/0.78);
    source *= source;
    source *= source;
    sky *= 1.0 + 15.0*source*(1.0-env.rainFactor);
  }
  #else
  float vh = 1.0 - viewDir.y*viewDir.y;
  float vh2 = vh*vh;
  vh2 = mix(vh2, mix(1.0, vh2*vh2, NL_SKY_VOID_FACTOR), step(viewDir.y, 0.0));
  vh2 = mix(vh2, 1.0, mg8);
  float vh4 = vh2*vh2;

  float gradient1 = vh4*vh4;
  float gradient2 = 0.8*gradient1 + 0.2*vh2;
  gradient1 *= gradient1;
  gradient1 = mix(gradient1*gradient1, 1.0, mg8);
  gradient2 = mix(gradient2, 1.0, mg8);

  float dawnFactor = 1.0-env.dayFactor*env.dayFactor;
  float df = mix(1.0, g2.x, dawnFactor*dawnFactor);
  vec3 sky = mix(skyCol.horizon, skyCol.horizonEdge, gradient1*df*df);
  sky = mix(skyCol.zenith, sky, gradient2*df);

  sky *= 0.5+0.5*gradient2;
  sky *= (1.0 + (2.0*mg8 + 7.0*mg8*mg8)*mask)*mix(1.0, mask, NL_SKY_VOID_DARKNESS);

  if (!isSkyPlane) {
    float source = max(0.0, (mg8-0.22)/0.78);
    source *= source;
    source *= source;
    sky *= 1.0 + 15.0*source*(1.0-env.rainFactor);
  }
  #endif

  #ifdef NL_RAINBOW
    if (!env.underwater) {
      float rainbowFade = 0.5 + 0.5*viewDir.y;
      rainbowFade *= rainbowFade;
      rainbowFade *= mix(NL_RAINBOW_CLEAR, NL_RAINBOW_RAIN, env.rainFactor);
      rainbowFade *= 0.5+0.5*env.dayFactor;
      sky += spectrum(24.2*(0.85-g.x))*rainbowFade*skyCol.horizon;
    }
  #endif

  return sky;
}

#ifdef NL_SKY_GODRAY
vec3 nlSkyGodRay(vec3 dir, nl_environment env, highp float t) {
  if (env.nether || env.end || env.underwater || dir.y <= 0.0) {
    return vec3_splat(0.0);
  }

  float sunVis = smoothstep(-0.10, 0.08, env.sunDir.y);
  sunVis *= 1.0 - 0.90*env.rainFactor;
  if (sunVis <= 0.001) {
    return vec3_splat(0.0);
  }

  vec3 S = normalize(env.sunDir);
  vec3 up = abs(S.y) > 0.96 ? vec3(0.0, 0.0, 1.0) : vec3(0.0, 1.0, 0.0);
  vec3 R = normalize(cross(up, S));
  vec3 U = cross(S, R);

  float z = dot(dir, S);
  float ang = atan2(dot(dir, U), dot(dir, R));
  float rad = acos(clamp(z, -1.0, 1.0));

  float w1 = 0.45*sin(ang*1.7 + t*0.011) + 0.20*sin(ang*3.1 - t*0.017);
  float w2 = 0.30*sin(ang*2.3 - t*0.013) + 0.15*sin(ang*4.7 + t*0.019);
  float b1 = 0.5 + 0.5*cos(ang*2.6 + w1 + 0.8);
  float b2 = 0.5 + 0.5*cos(ang*5.1 + w2 + 2.4);
  float b3 = 0.5 + 0.5*cos(ang*8.3 - w1*0.7 + 4.1);
  float shafts = 0.56*b1 + 0.28*b2 + 0.16*b3;
  shafts = smoothstep(NL_SKY_GODRAY_THRESHOLD, 0.78, shafts);

  float forward = smoothstep(-0.45, 0.05, z);
  float horizon = smoothstep(-0.03, 0.08, dir.y);
  float nearSun = 0.38 + 0.62*exp(-rad*rad*1.4);
  float dusk = 1.0 - smoothstep(-0.02, 0.55, env.sunDir.y);
  float lowSun = 0.58 + 0.42*dusk;

  float amount = NL_SKY_GODRAY*sunVis*forward*horizon*nearSun*lowSun*shafts;
  vec3 tint = mix(vec3(1.0, 0.95, 0.80), vec3(1.0, 0.68, 0.34), dusk);
  return tint*amount;
}
#endif

vec3 renderEndSky(vec3 horizonCol, vec3 zenithCol, vec3 viewDir, float t) {
  t *= 0.1;
  float a = atan2(viewDir.x, viewDir.z);

  float n1 = 0.5 + 0.5*sin(3.0*a + t + 10.0*viewDir.x*viewDir.y);
  float n2 = 0.5 + 0.5*sin(5.0*a + 0.5*t + 5.0*n1 + 0.1*sin(40.0*a -4.0*t));

  float waves = 0.7*n2*n1 + 0.3*n1;

  float grad = 0.5 + 0.5*viewDir.y;
  float streaks = waves*(1.0 - grad*grad*grad);
  streaks += (1.0-streaks)*smoothstep(1.0-waves, -1.0, viewDir.y);

  float f = 0.3*streaks + 0.7*smoothstep(1.0, -0.5, viewDir.y);
  float h = streaks*streaks;
  float g = h*h;
  g *= g;

  vec3 sky = mix(zenithCol, horizonCol, f*f);
  sky += (0.1*streaks + 2.0*g*g*g + h*h*h)*vec3(2.0,0.5,0.0);
  sky += 0.25*streaks*spectrum(sin(2.0*viewDir.x*viewDir.y+t));

  return sky;
}

vec3 nlRenderSky(nl_skycolor skycol, nl_environment env, vec3 viewDir, float t, bool isSkyPlane) {
  vec3 sky;
  viewDir.y = -viewDir.y;

  if (env.end) {
    sky = renderEndSky(skycol.horizon, skycol.zenith, viewDir, t);
  } else {
    sky = renderOverworldSky(skycol, env, viewDir, isSkyPlane);
    #ifdef NL_UNDERWATER_STREAKS
      // if (env.underwater) {
      //   float a = atan2(viewDir.x, viewDir.z);
      //   float grad = 0.5 + 0.5*viewDir.y;
      //   grad *= grad;
      //   float spread = (0.5 + 0.5*sin(3.0*a + 0.2*t + 2.0*sin(5.0*a - 0.4*t)));
      //   spread *= (0.5 + 0.5*sin(3.0*a - sin(0.5*t)))*grad;
      //   spread += (1.0-spread)*grad;
      //   float streaks = spread*spread;
      //   streaks *= streaks;
      //   streaks = (spread + 3.0*grad*grad + 4.0*streaks*streaks);
      //   sky += 2.0*streaks*skycol.horizon;
      // }
    #endif
  }

  return sky;
}

// shooting star
vec3 nlRenderShootingStar(vec3 viewDir, vec3 FOG_COLOR, float t) {
  // transition vars
  float h = t / (NL_SHOOTING_STAR_DELAY + NL_SHOOTING_STAR_PERIOD);
  float h0 = floor(h);
  t = (NL_SHOOTING_STAR_DELAY + NL_SHOOTING_STAR_PERIOD) * (h-h0);
  t = min(t/NL_SHOOTING_STAR_PERIOD, 1.0);
  float t0 = t*t;
  float t1 = 1.0-t0;
  t1 *= t1; t1 *= t1; t1 *= t1;

  // randomize size, rotation, add motion, add skew
  float r = fract(sin(h0) * 43758.545313);
  float a = 6.2831*r;
  float cosa = cos(a);
  float sina = sin(a);
  vec2 uv = viewDir.xz * (6.0 + 4.0*r);
  uv = vec2(cosa*uv.x + sina*uv.y, -sina*uv.x + cosa*uv.y);
  uv.x += t1 - t;
  uv.x -= 2.0*r + 3.5;
  uv.y += viewDir.y * 3.0;

  // draw star
  float g = 1.0-min(abs((uv.x-0.95))*20.0, 1.0); // source glow
  float s = 1.0-min(abs(8.0*uv.y), 1.0); // line
  s *= s*s*smoothstep(-1.0+1.96*t1, 0.98-t, uv.x); // decay tail
  s *= s*s*smoothstep(1.0, 0.98-t0, uv.x); // decay source
  s *= 1.0-t1; // fade in
  s *= 1.0-t0; // fade out
  s *= 0.7 + 16.0*g*g;
  s *= max(1.0-FOG_COLOR.r-FOG_COLOR.g-FOG_COLOR.b, 0.0); // fade out during day
  return s*vec3(0.8, 0.9, 1.0);
}

float nlStarLayer(vec2 p, float scale, float threshold, float speed, float seed, float t) {
  vec2 g = p*scale;
  vec2 id = floor(g);
  vec2 f = fract(g) - 0.5;
  float r = rand(id + seed);
  if (r > threshold) {
    vec2 o = vec2(rand(id + 1.37), rand(id + 8.21)) - 0.5;
    float d = max(abs(f.x - o.x*0.7), abs(f.y - o.y*0.7));
    float s = 1.0 - smoothstep(0.055, 0.095, d);
    float tw = 0.7 + 0.3*sin(t*speed + r*6.28318);
    return s*tw*(r-threshold)/(1.0-threshold);
  }
  return 0.0;
}

float nlStarNightF(float dayFactor) {
  return 1.0 - smoothstep(-0.18, 0.02, dayFactor);
}

vec3 nlRenderExtraStars(vec3 vdir, nl_environment env, float t) {
  if (env.underwater || vdir.y <= 0.0) {
    return vec3_splat(0.0);
  }
  float night = nlStarNightF(env.dayFactor);
  if (night <= 0.001 || env.rainFactor >= 0.99) {
    return vec3_splat(0.0);
  }
  vec2 p = vdir.xz/(1.0 + abs(vdir.y));
  float s1 = nlStarLayer(p, 90.0, 0.90, 2.0, 13.1, t);
  float s2 = nlStarLayer(p, 55.0, 0.95, 2.6, 47.3, t);
  float s3 = nlStarLayer(p, 26.0, 0.985, 3.2, 89.7, t);
  vec3 col = vec3(0.90, 0.93, 1.0)*s1;
  col += mix(vec3(1.0, 0.82, 0.65), vec3(0.78, 0.88, 1.0), rand(floor(p*55.0)))*s2*1.1;
  col += mix(vec3(1.0, 0.72, 0.55), vec3(0.85, 0.95, 1.0), rand(floor(p*26.0)))*s3*1.5;
  return col*night*(1.0-env.rainFactor);
}

// Galaxy stars - needs further optimization
vec3 nlRenderGalaxy(vec3 vdir, vec3 fogColor, nl_environment env, float t) {
  if (env.underwater) {
    return vec3_splat(0.0);
  }

  t *= NL_GALAXY_SPEED;

  // rotate space
  float cosb = sin(0.2*t);
  float sinb = cos(0.2*t);
  vdir.xy = mul(mat2(cosb, sinb, -sinb, cosb), vdir.xy);

  // noise
  float n0 = 0.5 + 0.5*sin(5.0*vdir.x)*sin(5.0*vdir.y - 0.5*t)*sin(5.0*vdir.z + 0.5*t);
  float n1 = noise3D(15.0*vdir + sin(0.85*t + 1.3));
  float n2 = noise3D(50.0*vdir + 1.0*n1 + sin(0.7*t + 1.0));
  float n3 = noise3D(200.0*vdir - 10.0*sin(0.4*t + 0.500));

  // stars
  n3 = smoothstep(0.04,0.3,n3+0.02*n2);
  float gd = vdir.x + 0.1*vdir.y + 0.1*sin(10.0*vdir.z + 0.2*t);
  float st = n1*n2*n3*n3*(1.0+70.0*gd*gd);
  st = (1.0-st)/(1.0+400.0*st);
  vec3 stars = (0.8 + 0.2*sin(vec3(8.0,6.0,10.0)*(2.0*n1+0.8*n2) + vec3(0.0,0.4,0.82)))*st;

  // glow
  float gfmask = abs(vdir.x)-0.15*n1+0.04*n2+0.25*n0;
  float gf = 1.0 - (vdir.x*vdir.x + 0.03*n1 + 0.2*n0);
  gf *= gf;
  gf *= gf*gf;
  gf *= 1.0-0.3*smoothstep(0.2, 0.3, gfmask);
  gf *= 1.0-0.2*smoothstep(0.3, 0.4, gfmask);
  gf *= 1.0-0.1*smoothstep(0.2, 0.1, gfmask);
  vec3 gfcol = normalize(vec3(n0, cos(2.0*vdir.y), sin(vdir.x+n0)));
  stars += (0.4*gf + 0.012)*mix(vec3(0.5, 0.5, 0.5), gfcol*gfcol, NL_GALAXY_VIBRANCE);

  stars *= mix(1.0, NL_GALAXY_DAY_VISIBILITY, env.dayFactor);

  return stars*(1.0-env.rainFactor);
}


#endif
