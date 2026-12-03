#ifdef NEW_CLOUD
#ifndef INSTANCING
  $input v_worldPos, v_underwaterRainTimeDay
#endif

#include <bgfx_shader.sh>
#include <newb/main.sh>

SAMPLER2D_AUTOREG(s_vanilla);

#ifndef INSTANCING
  #include <newb/main.sh>
  uniform vec4 TimeOfDay;
  uniform vec4 FogColor;
  uniform vec4 FogAndDistanceControl;
#endif

#define saturate(x) clamp(x, 0.0, 1.0)

#if NL_CLOUD_TYPE == 2
vec3 pixelated(vec2 uv, float timeVal) {
    float a = 0.0;
    float b = 0.0;
    float isTime = -timeVal * 0.03;
    vec2 shadeDirection = vec2(0.04, 0.03);
    float shadeFeather = 0.85;

    uv *= NL_CLOUD_TYPE2_HEIGHT_OFFSET;

    for (int i = 0; i < NL_CLOUD_TYPE2_LAYERS; i++) {
        uv /= NL_CLOUD_TYPE2_LOOP_SPACING;
        float tex = texture2DLod(s_vanilla, (uv + isTime) * (1.0 / 256.0), 0.0).r;
        float r = smoothstep(0.0, 0.8, tex);
        a = max(a, r);
    }

    vec2 shadeSampleUv = uv + isTime - shadeDirection;
    float shadeTex = texture2DLod(s_vanilla, shadeSampleUv * (1.0 / 256.0), 0.0).r;

    float lowerBound = 0.35 - shadeFeather;
    float upperBound = 0.35 + shadeFeather;
    float shadeShape = smoothstep(lowerBound, upperBound, shadeTex);

    b = saturate(shadeShape);
    a = smoothstep(0.1, 0.15, a);
    a -= b * a * NL_CLOUD_TYPE2_SHADE_INTENSITY;
    return vec3(saturate(a));
}
#endif

void main() {
  #ifndef INSTANCING
    vec3 viewDir = normalize(v_worldPos);

    nl_environment env;
    env.end = false;
    env.nether = false;
    env.underwater = v_underwaterRainTimeDay.x > 0.5;
    env.rainFactor = v_underwaterRainTimeDay.y;
    env.dayFactor = v_underwaterRainTimeDay.w;
    env.fogCol = FogColor.rgb;
    env = calculateSunParams(env, TimeOfDay.x);

    nl_skycolor skycol = nlSkyColors(env);

    vec3 skyColor = nlRenderSky(skycol, env, -viewDir, v_underwaterRainTimeDay.z, true);
    #ifdef NL_SHOOTING_STAR
      skyColor += NL_SHOOTING_STAR*nlRenderShootingStar(viewDir, env.fogCol, v_underwaterRainTimeDay.z);
    #endif
    #ifdef NL_GALAXY_STARS
      skyColor += NL_GALAXY_STARS*nlRenderGalaxy(viewDir, env.fogCol, env, v_underwaterRainTimeDay.z);
    #endif

    vec3 cloudLighting = vec3(0.0, 0.0, 0.0);
    float cloudAlpha = 0.0;

    if (viewDir.y > 0.08 && !env.underwater) {
      float rainFactor = v_underwaterRainTimeDay.y;
      float timeVal = v_underwaterRainTimeDay.z;
      float skyIntersect = 1.0 / viewDir.y;

      if (skyIntersect < 50.0) {
        float distanceMask = smoothstep(50.0, 5.0, skyIntersect);
        float horizonMask = smoothstep(0.08, 0.25, viewDir.y) * distanceMask;

        vec3 colorDayTop       = vec3(3.0, 3.5, 4.0);
        vec3 colorDayBottom    = vec3(0.7, 0.9, 1.1);
        vec3 colorGoldenTop    = vec3(8.0, 2.5, 0.4);
        vec3 colorGoldenBottom = vec3(0.8, 0.15, 0.05);

        vec3 colorNightTop     = vec3(0.2, 0.4, 0.6);
        vec3 colorNightBottom  = vec3(0.05, 0.07, 0.09);
        vec3 colorRainTop      = vec3(0.40, 0.45, 0.50);
        vec3 colorRainBottom   = vec3(0.15, 0.18, 0.20);

        float sunHeight = env.sunDir.y;
        float goldenFactor = smoothstep(-0.1, 0.0, sunHeight) * (1.0 - smoothstep(0.0, 0.25, sunHeight));
        goldenFactor       *= (1.0 - rainFactor);

        float nightFactor  = 1.0 - smoothstep(-0.1, 0.0, sunHeight);

        vec3 finalTop    = mix(colorDayTop,    colorGoldenTop,    goldenFactor);
        finalTop         = mix(finalTop,       colorNightTop,     nightFactor);
        finalTop         = mix(finalTop,       colorRainTop,      rainFactor);

        vec3 finalBottom = mix(colorDayBottom, colorGoldenBottom, goldenFactor);
        finalBottom      = mix(finalBottom,    colorNightBottom,  nightFactor);
        finalBottom      = mix(finalBottom,    colorRainBottom,   rainFactor);

        #if NL_CLOUD_TYPE == 2
          vec2 cp = (viewDir.xz * skyIntersect) * 0.45;

          vec3 cloudNoise = pixelated(cp, timeVal);
          cloudAlpha = clamp(length(cloudNoise.r), 0.0, 1.0) * horizonMask;

          float baseGlow       = clamp(cloudNoise.r * 1.35, 0.0, 1.0);
          float rainGlowFactor = mix(pow(baseGlow, 0.5), baseGlow, rainFactor);

          cloudLighting = mix(finalBottom, finalTop, rainGlowFactor);
          cloudLighting += colorGoldenTop * goldenFactor * rainGlowFactor * 0.5;

          if (cloudAlpha > 0.0) {
              skyColor = mix(skyColor, cloudLighting, cloudAlpha);
          }
        #endif
      }
    }

    skyColor = colorCorrection(skyColor);
    gl_FragColor = vec4(skyColor, 1.0);
  #else
    gl_FragColor = vec4(0.0, 0.0, 0.0, 0.0);
  #endif
}

#else
#ifndef INSTANCING
  $input v_worldPos, v_underwaterRainTimeDay
#endif

#include <bgfx_shader.sh>

#ifndef INSTANCING
  SAMPLER2D_AUTOREG(s_NoiseTexture);
  // noise texture driving the aurora curtain - declared before main.sh so the
  // shared aurora function in newb/functions/clouds.h (included by main.sh)
  // can sample it in both the Sky dome and the RenderChunk water mirror.
  SAMPLER2D_AUTOREG(s_NoiseVoxel);
  // bicubic painted-cloud noise (Download/clouds/NoiseTexture.png) - bound via
  // buffers/BsbeNoise.json, only used by the BICUBIC_CLOUDS subpack
  #ifdef BICUBIC_CLOUDS
    SAMPLER2D_AUTOREG(s_BsbeNoise);
    #define NL_BSBE_SKY_DECLARED
  #endif
  #define NL_ROUNDED_CLOUDS
  #define NL_AURORA_REFLECTION
  #include <newb/main.sh>
  #include <newb/functions/yss_stars.h>
  #include <newb/functions/night_band.h>
  #ifdef ULTRA_CLOUDS
    #include <newb/functions/yss_clouds.h>
  #endif
  uniform vec4 TimeOfDay;
  uniform vec4 FogColor;
  uniform vec4 FogAndDistanceControl;
  uniform vec4 CameraPosition;

  // the aurora borealis curtain lives in newb/functions/clouds.h
  // (nlAuroraBorealis) so the water mirror in RenderChunk draws the exact
  // same shape.
  #ifdef EDITOR_CLOUDS
  // ok.txt FULL CODE PORT (Download/ok.txt 102 lines, STEPS 5) - Sky-dome version.
  // ok.txt Shadertoy original: resolution/time/touch + gl_FragCoord + sky-gradient + sun + 5-step volumetric.
  // Yahan 1:1 port: hash13/vnoise/density/raymarch/light/horizon-fade same, sirf rd=viewDir, t=dome-time,
  // sky=nlRenderSky (Minecraft din/sunset/raat/barish), jitter=rd.xy (dome me fragCoord nahi).
  #define EDITOR_STEPS 5
  #define EDITOR_CB 80.0
  #define EDITOR_CT 140.0
  #define EDITOR_COV 0.5
  #define EDITOR_SPEED 2.0
  #define EDITOR_H0 0.06
  #define EDITOR_H1 0.32
  float editorHash13(vec3 p) {
    p = mod(p, 50.0);
    p = fract(p * 0.3183099 + vec3(0.1, 0.2, 0.3));
    p *= 17.0;
    return fract(p.x * p.y * p.z * (p.x + p.y + p.z));
  }
  float editorVNoise(vec3 x) {
    vec3 p = floor(x);
    vec3 f = fract(x);
    f = f * f * (3.0 - 2.0 * f);
    float n000 = editorHash13(p);
    float n100 = editorHash13(p + vec3(1.0, 0.0, 0.0));
    float n010 = editorHash13(p + vec3(0.0, 1.0, 0.0));
    float n110 = editorHash13(p + vec3(1.0, 1.0, 0.0));
    float n001 = editorHash13(p + vec3(0.0, 0.0, 1.0));
    float n101 = editorHash13(p + vec3(1.0, 0.0, 1.0));
    float n011 = editorHash13(p + vec3(0.0, 1.0, 1.0));
    float n111 = editorHash13(p + vec3(1.0, 1.0, 1.0));
    return mix(mix(mix(n000, n100, f.x), mix(n010, n110, f.x), f.y),
               mix(mix(n001, n101, f.x), mix(n011, n111, f.x), f.y), f.z);
  }
  float editorDensity(vec3 p, float t) {
    float h = (p.y - EDITOR_CB) / (EDITOR_CT - EDITOR_CB);
    float shape = smoothstep(0.0, 0.2, h) * (1.0 - smoothstep(0.5, 1.0, h));
    vec3 q = p * 0.02 + vec3(t * EDITOR_SPEED * 0.01, 0.0, 0.0);
    float n = editorVNoise(q) * 0.68 + editorVNoise(q * 2.4 + vec3(3.1, 1.7, 5.3)) * 0.32;
    return clamp((n - (1.0 - EDITOR_COV)) * shape * 4.0, 0.0, 1.0);
  }
  #endif

  // ---- Download/clouds: BSBE bicubic painted sky-dome clouds ----
  // Used by the "High (Realistic Clouds)" subpack (define BICUBIC_CLOUDS).
  #ifdef BICUBIC_CLOUDS
  float bsbeHash(float h) {
    return fract(sin(h) * 43758.5453);
  }

  #ifdef NL_SKY_CLOUDS_NOISE_TEX
    float bsbeVoronoi(vec2 pos) {
      return texture2DLod(s_BsbeNoise, pos * (1.0 / NL_SKY_CLOUDS_NOISE_CELLS), 0.0).r;
    }
  #else
    float bsbeVoronoi(vec2 pos) {
      vec2 p = floor(pos);
      vec2 f = fract(pos);
      float dist = 1.0;
      for (float y = -1.0; y <= 1.0; y++) {
        for (float x = -1.0; x <= 1.0; x++) {
          vec2 ne = vec2(x, y);
          vec2 pn = p + ne;
          float n = pn.x + pn.y * 57.0;
          dist = min(dist, length(ne + bsbeHash(n) - f));
        }
      }
      return dist;
    }
  #endif

  float bsbeFbm(vec2 pos, float pDens, float fTime, int nOct) {
    float sum = 0.0;
    float sDens = 1.0;
    pos += fTime * 0.001 * NL_SKY_CLOUDS_SPEED;
    for (int i = 0; i < 4; i++) {
      if (i < nOct) sum += bsbeVoronoi(pos) * sDens * pDens;
      else          sum += 0.42 * sDens * pDens;
      sDens *= 0.5;
      pos *= 2.5;
      pos += fTime * 0.05 * NL_SKY_CLOUDS_SPEED;
    }
    return saturate(1.0 - sum);
  }

  vec3 bsbeSatur(vec3 c, float sat) {
    float lum = dot(c, vec3(0.2125, 0.7154, 0.0721));
    return mix(vec3_splat(lum), c, sat);
  }

  vec3 bsbeClouds(vec3 color, vec3 nPos, float fTime, vec3 horC, vec3 zenC, vec2 fragCoord) {
    vec2 cloudP = (nPos.xz / nPos.y) * NL_SKY_CLOUDS_SCALE;
    cloudP -= cloudP * bsbeHash(fragCoord.x + fragCoord.y * 57.0) * 0.05;

    float sDens = NL_SKY_CLOUDS_DENSITY;
    vec3 cloDirC = horC * NL_SKY_CLOUDS_BRIGHTNESS;
    vec3 cloAmbC = bsbeSatur(zenC, 0.7);

    float lodY = nPos.y / NL_SKY_CLOUDS_LOD_Y;
    int nOct = int(step(1.0, lodY) + step(1.58, lodY) + step(2.5, lodY) + step(3.95, lodY));
    if (nOct > 0) {
      for (int i = 0; i < NL_SKY_CLOUDS_LAYERS; i++) {
        float cloudM = bsbeFbm(cloudP, sDens, fTime, nOct);
        cloDirC = mix(cloDirC, cloAmbC, NL_SKY_CLOUDS_AMBIENT_MIX);
        color = mix(color, cloDirC, cloudM * smoothstep(0.0, NL_SKY_CLOUDS_HORIZON_FADE, nPos.y));
        sDens += (i <= 6) ? -0.1 : 0.1;
        cloudP -= cloudP * NL_SKY_CLOUDS_LAYER_SQUEEZE;
      }
    }
    return color;
  }
  #endif
#endif

void main() {
  #ifndef INSTANCING
    vec3 viewDir = normalize(v_worldPos);

    nl_environment env;
    env.end = false;
    env.nether = false;
    env.underwater = v_underwaterRainTimeDay.x > 0.5;
    env.rainFactor = v_underwaterRainTimeDay.y;
    env.dayFactor = v_underwaterRainTimeDay.w;
    env.fogCol = FogColor.rgb;
    env = calculateSunParams(env, TimeOfDay.x);

    nl_skycolor skycol = nlOverworldSkyColors(env);

    vec3 skyColor = nlRenderSky(skycol, env, -viewDir, v_underwaterRainTimeDay.z, true);

    #ifdef NL_NARESH_SKY
      // Naresh dusk sky: same base + dusk tint that drives the horizon fog.
      float nrsDusk = nlNrsDuskStrength(env)*NL_NARESH_SKY_MIX*env.sunsetSide;
      if (nrsDusk > 0.001) {
        vec3 nrsSky = nlNrsSkyBase(viewDir, env.sunDir, env.rainFactor);
        skyColor = mix(skyColor, nrsSky, nrsDusk);
      }
    #endif

    #ifdef NL_GALAXY_STARS
      skyColor += NL_GALAXY_STARS*nlRenderGalaxy(viewDir, env.fogCol, env, v_underwaterRainTimeDay.z);
    #endif

    #ifdef NL_NIGHT_BAND
    if (!env.underwater) {
      float bandNight = 1.0 - smoothstep(-0.05, 0.18, env.dayFactor);
      float bandVis = smoothstep(0.0, 0.18, viewDir.y);
      float bandFade = bandNight*bandVis*(1.0-env.rainFactor);
      if (bandFade > 0.001) {
        skyColor += NL_NIGHT_BAND_POWER*bandFade*nlRenderNightBand(viewDir, v_underwaterRainTimeDay.z);
      }
    }
    #endif

    // aurora borealis (night only, hidden by rain and underwater)
    if (!env.underwater) {
      float VdotU = clamp(viewDir.y, 0.0, 1.0);
      float nightFactor = 1.0 - smoothstep(-0.02, 0.32, env.dayFactor);
      if (nightFactor > 0.001 && VdotU > 0.15) {
        float dither = fract(sin(dot(viewDir.xy, vec2(12.9898, 78.233))) * 43758.5453);
        vec3 aurora = nlAuroraBorealis(
          viewDir, VdotU, dither, env.rainFactor,
          CameraPosition.xz, v_underwaterRainTimeDay.z
        );
        skyColor += NL_AURORA_TEX*aurora*nightFactor;
      }
    }

    #ifdef NL_EXTRA_STARS
      skyColor += NL_EXTRA_STARS*nlRenderExtraStars(viewDir, env, v_underwaterRainTimeDay.z);
    #endif

    #ifdef NL_YSS_COMET
    if (!env.underwater) {
      vec3 yssFp = viewDir*3.0/max(viewDir.y, 0.001);
      float yssStp = nlYssLinestep(40.0, 20.0, length(yssFp.xz));
      float yssNt = nlYssNight(env.dayFactor)*(1.0-env.rainFactor);
      if (yssNt > 0.001 && viewDir.y > 0.0) {
        vec3 yssComet = nlYssToLinear(vec3(1.1,1.9,2.5));
        skyColor = mix(skyColor, yssComet, yssStarMove(yssFp.xz, v_underwaterRainTimeDay.z)*yssStp*yssNt);
      }
    }
    #endif

    #if defined(NL_NARESH_CLOUDS)
      if (!env.underwater && viewDir.y > 0.001) {
        skyColor = nlNrsCloudLayers(skyColor, viewDir, env, v_underwaterRainTimeDay.z, 1.0);
      }
    #elif defined(ULTRA_CLOUDS)
      if (!env.underwater && viewDir.y > 0.001) {
        vec4 yssClouds = yssRenderClouds(viewDir, v_underwaterRainTimeDay.z, env.dayFactor, env.rainFactor);
        skyColor.rgb = mix(skyColor.rgb, yssClouds.rgb, clamp(yssClouds.a, 0.0, 1.0));
      }
    #else
    #ifdef EDITOR_CLOUDS
    // ok.txt main() FULL PORT - 5-step raymarch + horizon-fade.
    // ok.txt: rd from uv, sun fixed, sky-gradient + pow(sd,32)*0.6, t0/t1 with max(rd.y,0.08), jitter fragCoord,
    // d>0.02, light=exp(-d*2.2), c=mix(dark,bright,light)+sun*pow(sd,6)*(0.25+0.35*light),
    // a=1-exp(-d*dt*0.08), T break 0.04, fade smoothstep(0.06,0.32), col=mix(col,acc+sky*T,fade).
    // Yahan: rd=viewDir, sun=sunDir/moonDir, t=dome-time, sky=nlRenderSky, jitter=rd.xy. Baaki 1:1.
    if (!env.underwater && viewDir.y > EDITOR_H0 * 0.5) {
      vec3 rd = viewDir;
      vec3 sunDir = env.sunDir.y > 0.0 ? env.sunDir : env.moonDir;
      float sd = max(dot(rd, sunDir), 0.0);
      float t = v_underwaterRainTimeDay.z;
      float t0 = EDITOR_CB / max(rd.y, 0.08);
      float t1 = EDITOR_CT / max(rd.y, 0.08);
      float dt = (t1 - t0) / float(EDITOR_STEPS);
      float jitter = fract(sin(dot(rd.xy, vec2(12.9898, 78.233))) * 43758.5453);
      float marchT = t0 + dt * jitter;
      float T = 1.0;
      vec3 acc = vec3(0.0);
      for (int i = 0; i < 5; i++) {
        if (i >= EDITOR_STEPS) break;
        vec3 p = rd * marchT;
        float d = editorDensity(p, t);
        if (d > 0.02) {
          float light = exp(-d * 2.2);
          vec3 c = mix(vec3(0.45, 0.52, 0.65), vec3(1.0, 0.97, 0.9), light);
          c += vec3(1.0, 0.9, 0.7) * pow(max(sd, 0.001), 6.0) * (0.25 + 0.35 * light);
          float a = 1.0 - exp(-d * dt * 0.08);
          acc += c * a * T;
          T *= 1.0 - a;
          if (T < 0.04) break;
        }
        marchT += dt;
      }
      // Minecraft sky-rang me dhalo: din/sunset/raat/barish
      acc = nlSkyCloudTint(acc, skycol.horizon, env.dayFactor, env.rainFactor);
      vec3 vol = acc + skyColor.rgb * T;
      float fade = smoothstep(EDITOR_H0, EDITOR_H1, rd.y);
      skyColor.rgb = mix(skyColor.rgb, vol, fade);
    }
    #else
    // EDITOR_CLOUDS off: neeche wale dome-clouds
    // BICUBIC_CLOUDS subpack ("High (Realistic Clouds)"): Download/clouds
    // painted bicubic clouds (texture noise), baaki dome-clouds nahi bante.
    #ifdef BICUBIC_CLOUDS
      if (!env.underwater && env.rainFactor < 0.99) {
        // day = plain white; night/dusk/rain = sky-tinted clouds
        vec3 bsbeCol = nlBsbeCloudColor(skycol, env);
        vec3 withClouds = bsbeClouds(skyColor, viewDir, v_underwaterRainTimeDay.z,
                                     bsbeCol/NL_SKY_CLOUDS_BRIGHTNESS, bsbeCol, gl_FragCoord.xy);
        skyColor = mix(withClouds, skyColor, env.rainFactor);
      }
    #else
    // REALISTIC_CLOUDS subpack: y.png noise-texture wale 8-layer badal.
    // Chunne par baaki dome-clouds nahi bante (double-draw nahi).
    #ifdef REALISTIC_CLOUDS
      if (!env.underwater && viewDir.y > 0.001) {
        vec3 rcSun = env.sunDir.y > 0.0 ? env.sunDir : env.moonDir;
        vec4 rc = nlRealClouds(viewDir, rcSun, v_underwaterRainTimeDay.z);
        rc.rgb = nlSkyCloudTint(rc.rgb, skycol.horizon, env.dayFactor, env.rainFactor);
        float rcOp = smoothstep(0.03, 0.3, viewDir.y);
        skyColor.rgb = mix(skyColor.rgb, rc.rgb, clamp(rc.a*rcOp, 0.0, 1.0));
      }
    #else
    // Low/Medium pixel mesh clouds Clouds material me draw hote hain.
    #ifndef NL_PIXEL_CLOUDS
    // procedural vibrant clouds (cheap, no texture)
    #ifdef NL_SKY_CLOUDS
      if (!env.underwater && viewDir.y > 0.001) {
        float scale = 0.8 / viewDir.y;
        float cloudA = nlVibrantClouds(viewDir.xz*scale, 0.004*scale, v_underwaterRainTimeDay.z);
        cloudA *= smoothstep(0.05, 0.35, viewDir.y);   // horizon fade
        cloudA *= NL_SKY_CLOUD_OPACITY;

        // cloud color POORA sky-rang me: din safed, sunset narangi,
        // raat gehra neela, barish grey
        vec3 cloudCol = nlVibrantCloudColor(env.dayFactor, sunLightTint(env.dayFactor, env.rainFactor), skycol.horizon, env.rainFactor);
        skyColor.rgb = mix(skyColor.rgb, cloudCol, clamp(cloudA, 0.0, 1.0));
      }
      // Medium second layer (my-style top echo, ESTN DCLOUDS jaisa):
      // sparse bade puffs vibrant base ke upar.
      #ifdef MEDIUM
      if (!env.underwater && viewDir.y > 0.001) {
        float scale2 = 0.3 / viewDir.y;
        float cloudA2 = nlVibrantClouds(viewDir.xz*scale2 + vec2(3.7,9.1), 0.004*scale2, v_underwaterRainTimeDay.z + 40.0);
        cloudA2 *= smoothstep(0.05, 0.35, viewDir.y);
        cloudA2 = clamp((cloudA2-0.55)*1.6, 0.0, 1.0)*0.7;
        float dayLight2 = clamp(env.dayFactor*0.5 + 0.5, 0.0, 1.0);
        vec3 topCol = mix(vec3(0.60,0.66,0.75), vec3(1.08,1.06,1.02), clamp(cloudA2, 0.0, 1.0));
        topCol *= 0.12 + 0.88*dayLight2;
        // POORA sky-rang: horizon dye + sunset kiss + raat dark + barish
        topCol *= skycol.horizon*0.85 + vec3_splat(0.35);
        #ifdef NL_ATMO_SUNSET
          topCol = mix(topCol, topCol*(NL_ATMO_SUNSET*1.2 + vec3(0.35,0.12,0.10)), nlDuskF(env.dayFactor)*0.7);
        #endif
        topCol = mix(topCol, NL_NIGHT_CLOUD_COL*0.7, nlNightF(env.dayFactor));
        topCol *= 1.0 - 0.45*(1.0 - smoothstep(-0.08, 0.12, env.dayFactor));
        topCol *= 1.0 - 0.30*env.rainFactor;
        skyColor.rgb = mix(skyColor.rgb, topCol, clamp(cloudA2, 0.0, 1.0)*NL_SKY_CLOUD_OPACITY);
      }
      #endif
    #else
      // Low (NO_REFLECTIONS): dome clean - box-mesh ESTN clouds cover karte
      // hain (double-draw nahi). Baaki sab rounded dome.
      #ifndef NO_REFLECTIONS
      #ifdef BLOCKY_CLOUDS
      if (!env.underwater && viewDir.y > 0.001) {
        float t = v_underwaterRainTimeDay.z;
        vec2 cloudPlane = viewDir.xz/max(viewDir.y, NL_BLOCKY_CLOUD_MIN_Y);
        cloudPlane *= NL_BLOCKY_CLOUD_SCALE;
        float cloudMask = nlBlockyCloudMask(cloudPlane, t*NL_BLOCKY_CLOUD_SPEED);
        float cloudShade = smoothstep(0.0, 0.85, cloudMask);
        vec3 cloudCol = mix(NL_BLOCKY_CLOUD_SHADOW_COL, NL_BLOCKY_CLOUD_DAY_COL, cloudShade);
        cloudCol = nlSkyCloudTint(cloudCol, skycol.horizon, env.dayFactor, env.rainFactor);
        float horizonFade = smoothstep(0.02, 0.22, viewDir.y);
        float cloudOpacity = clamp(cloudMask*NL_BLOCKY_CLOUD_OPACITY*horizonFade, 0.0, 0.95);
        skyColor.rgb = mix(skyColor.rgb, cloudCol, cloudOpacity);
      }
      #elif defined(MEDIUM)
      if (!env.underwater && viewDir.y > 0.001) {
        float t = v_underwaterRainTimeDay.z;
        float cloudMask = nlOptCloudMask(viewDir, t);
        float cloudShade = smoothstep(0.0, 0.85, cloudMask);
        vec3 cloudCol = mix(NL_MEDIUM_CLOUD_SHADOW_COL, NL_MEDIUM_CLOUD_DAY_COL, cloudShade);
        cloudCol = nlSkyCloudTint(cloudCol, skycol.horizon, env.dayFactor, env.rainFactor);
        float horizonFade = smoothstep(0.02, 0.22, viewDir.y);
        float cloudOpacity = clamp(cloudMask*NL_MEDIUM_CLOUD_OPACITY*horizonFade, 0.0, 0.9);
        skyColor.rgb = mix(skyColor.rgb, cloudCol, cloudOpacity);
      }
      // default (High): texture rounded dome
      #else
      // raymarched rounded clouds (RoundedClouds from cloud.txt), the default
      // replacement for the old blocky box clouds
      if (!env.underwater && viewDir.y > 0.001) {
        float jitter = fract(sin(dot(viewDir.xy, vec2(12.9898, 78.233))) * 43758.5453);
        vec4 clouds = nlRoundedClouds(viewDir, v_underwaterRainTimeDay.z, jitter);
        // POORA sky-rang + dark: sunset narangi, raat gehra, barish grey
        clouds.rgb = nlSkyCloudTint(clouds.rgb, skycol.horizon, env.dayFactor, env.rainFactor);
        float opacity = smoothstep(0.1, 0.3, viewDir.y);
        float cloudMask = clouds.a * 0.5 * opacity;
        skyColor.rgb = mix(skyColor.rgb, clouds.rgb, cloudMask);
      }
      #endif // BLOCKY_CLOUDS / MEDIUM
      #endif // NO_REFLECTIONS
    #endif // NL_SKY_CLOUDS
    #endif // NL_PIXEL_CLOUDS
    #endif // REALISTIC_CLOUDS
    #endif // BICUBIC_CLOUDS
    #endif // EDITOR_CLOUDS
    #endif // ULTRA_CLOUDS

    // stars/shooting stars last so clouds don't hide them
    #ifdef NL_SHOOTING_STAR
      float nlStarNight = 1.0 - smoothstep(-0.08, 0.12, env.dayFactor);
      skyColor += NL_SHOOTING_STAR*nlRenderShootingStar(viewDir, env.fogCol, v_underwaterRainTimeDay.z)*nlStarNight;
    #endif

    #ifdef NL_DUSK_DARKEN
      float duskDark = 1.0 - smoothstep(0.0, 0.4, abs(env.dayFactor));
      duskDark *= 1.0 - 0.5*env.rainFactor;
      skyColor *= mix(1.0, NL_DUSK_DARKNESS, duskDark);
    #endif

    skyColor = colorCorrection(skyColor);

    gl_FragColor = vec4(skyColor, 1.0);
  #else
    gl_FragColor = vec4(0.0, 0.0, 0.0, 0.0);
  #endif
}

#endif
