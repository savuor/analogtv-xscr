/* analogtv, Copyright (c) 2003-2018 Trevor Blackwell <tlb@tlb.org>
 *
 * Permission to use, copy, modify, distribute, and sell this software and its
 * documentation for any purpose is hereby granted without fee, provided that
 * the above copyright notice appear in all copies and that both that
 * copyright notice and this permission notice appear in supporting
 * documentation.  No representations are made about the suitability of this
 * software for any purpose.  It is provided "as is" without express or
 * implied warranty.
 */

/*

  This is the code for implementing something that looks like a conventional
  analog TV set. It simulates the following characteristics of standard
  televisions:

  - Realistic rendering of a composite video signal
  - Compression & brightening on the right, as the scan gets truncated
    because of saturation in the flyback transformer
  - Blooming of the picture dependent on brightness
  - Overscan, cutting off a few pixels on the left side.
  - Colored text in mixed graphics/text modes

  It's amazing how much it makes your high-end monitor look like at large
  late-70s TV. All you need is to put a big "Solid State" logo in curly script
  on it and you'd be set.

  In DirectColor or TrueColor modes, it generates pixel values
  directly from RGB values it calculates across each scan line. In
  PseudoColor mode, it consider each possible pattern of 5 preceding
  bit values in each possible position modulo 4 and allocates a color
  for each. A few things, like the brightening on the right side as
  the horizontal trace slows down, aren't done in PseudoColor.

  I originally wrote it for the Apple ][ emulator, and generalized it
  here for use with a rewrite of xteevee and possibly others.

  A maxim of technology is that failures reveal underlying mechanism.
  A good way to learn how something works is to push it to failure.
  The way it fails will usually tell you a lot about how it works. The
  corollary for this piece of software is that in order to emulate
  realistic failures of a TV set, it has to work just like a TV set.
  So there is lots of DSP-style emulation of analog circuitry for
  things like color decoding, H and V sync following, and more. In
  2003, computers are just fast enough to do this at television signal
  rates. We use a 14 MHz sample rate here, so we can do on the order
  of a couple hundred instructions per sample and keep a good frame
  rate.

  Trevor Blackwell <tlb@tlb.org>
*/

/*
  2014-04-20, Dave Odell <dmo2118@gmail.com>:
  API change: Folded analogtv_init_signal and *_add_signal into *_draw().
  Added SMP support.
  Replaced doubles with floats, including constants and transcendental functions.
  Fixed a bug or two.
*/

/* 2015-02-27, Tomasz Sulej <tomeksul@gmail.com>:
   - tint_control variable is used now
   - removed unusable hashnoise code
 */

/*
  2016-10-09, Dave Odell <dmo2118@gmail.com>:
  Updated for new xshm.c.
*/

#include "precomp.hpp"

#include "analogtv.hpp"
#include "utils.hpp"

namespace atv
{

/* #define DEBUG 1 */

// power up ramp, from 0 to 1, exponentially saturating function for power-up behavior
// powerUp: current power-up time
// tc: time scale, the bigger the value, the slower the ramp
// start: time at which power-up starts
// over: overshoot factor
constexpr float puramp(float powerUp, float tc, float start, float over)
{
  float pt = powerUp - start;

  if (pt < 0.0f) return 0.0f;
  if (pt > 900.0f || pt / tc > 8.0f) return 1.0f;

  float ret = (1.0f-expf(-pt/tc))*over;

  if (ret > 1.0f) return 1.0f;
  return ret*ret;
}

/*
  There are actual standards for TV signals: NTSC and RS-170A describe the
  system used in the US and Japan. Europe has slightly different systems, but
  not different enough to make substantially different screensaver displays.
  Sadly, the standards bodies don't do anything so useful as publish the spec on
  the web. Best bets are:

    http://www.ee.washington.edu/conselec/CE/kuhn/ntsc/95x4.htm
    http://www.ntsc-tv.com/ntsc-index-02.htm

  In DirectColor or TrueColor modes, it generates pixel values directly from RGB
  values it calculates across each scan line. In PseudoColor mode, it consider
  each possible pattern of 5 preceding bit values in each possible position
  modulo 4 and allocates a color for each. A few things, like the brightening on
  the right side as the horizontal trace slows down, aren't done in PseudoColor.

  I'd like to add a bit of visible retrace, but it conflicts with being able to
  bitcopy the image when fast scrolling. After another couple of CPU
  generations, we could probably regenerate the whole image from scratch every
  time. On a P4 2 GHz it can manage this fine for blinking text, but scrolling
  looks too slow.
*/

static const double float_low8_ofs=8388608.0;


void AnalogTV::configureSize(int _outWidth, int _outHeight)
{
  this->outWidth  = _outWidth;
  this->outHeight = _outHeight;

  /* If the window is very small, don't let the image we draw get lower
     than the actual TV resolution (266x200.)

     If the aspect ratio of the window is close to a 4:3 or 16:9 ratio --
     or if it is a completely weird aspect ratio --
     then scale the image to exactly fill the window.

     Otherwise, center the image either horizontally or vertically,
     letterboxing or pillarboxing (but not both).

     If it's very close (2.5%) to a multiple of VISLINES, make it exact
     For example, it maps 1024 => 1000.
  */
  const double percent = 0.15;
  const double min_ratio =  4.0 / 3.0 * (1 - percent);
  const double max_ratio = 16.0 / 9.0 * (1 + percent);
  const double crazy_min_ratio = 10.0;
  const double crazy_max_ratio = 1.0/crazy_min_ratio;

  int hlim = this->outHeight;
  int wlim = this->outWidth;
  const double ratio = wlim / (double) hlim;

  std::string debugPrint1 = std::to_string(wlim) + "x" + std::to_string(hlim);
  std::string debugPrint2 = " in " + std::to_string(this->outWidth) + "x" + std::to_string(this->outHeight);
  std::string debugPrint3 = " (" + std::to_string(min_ratio) + " < " + std::to_string(ratio) + " < " + std::to_string(max_ratio) + ")";
  if (wlim < ANALOGTV_VISLINES * 4 / 3 || hlim < ANALOGTV_VISLINES)
  {
    wlim = ANALOGTV_VISLINES * 4 / 3;
    hlim = ANALOGTV_VISLINES;
    // debug mode
    Log::write(3, "size: minimal: " + debugPrint1 + debugPrint2 + debugPrint3);
  }
  else if (ratio > min_ratio && ratio < max_ratio)
  {
    // debug mode
    Log::write(3, "size: close enough: " + debugPrint1 + debugPrint3);
  }
  else if (ratio >= max_ratio)
  {
    wlim = (int)(hlim*max_ratio);
    // debug mode
    Log::write(3, "size: center H: " + debugPrint1 + debugPrint2 + debugPrint3);
  }
  else /* ratio <= min_ratio */
  {
    hlim = (int)(wlim/min_ratio);
    // debug mode
    Log::write(3, "size: center V: " + debugPrint1 + debugPrint2 + debugPrint3);
  }

  if (ratio < crazy_min_ratio || ratio > crazy_max_ratio)
  {
    if (ratio < crazy_min_ratio)
      hlim = this->outHeight;
    else
      wlim = this->outWidth;
    // debug mode
    Log::write(3, "size: aspect: " + debugPrint1 + debugPrint2 + debugPrint3);
  }

  // Snap the height to the nearest multiple of ANALOGTV_VISLINES if it's close enough
  const double height_snap = 0.025;
  int height_diff = ((hlim + ANALOGTV_VISLINES/2) % ANALOGTV_VISLINES) - ANALOGTV_VISLINES/2;
  if (height_diff != 0 && abs(height_diff) < hlim * height_snap)
  {
    hlim -= height_diff;
  }

  /* Most times this doesn't change */
  if (wlim != this->usewidth || hlim != this->useheight)
  {
    this->usewidth=wlim;
    this->useheight=hlim;

    this->rawRgbBuffer.create(ANALOGTV_VISLINES, wlim, CV_32FC3);
  }
}

AnalogTV::AnalogTV(uint64_t seed) :
  agclevel(),

  usewidth(),
  useheight(),
  outWidth(),
  outHeight(),

  shrinkpulse(),
  crtload(),
  gamma_correction_table(),

  tint_i(),
  tint_q(),

  cur_hsync(),
  line_hsync(),
  cur_vsync(),
  cb_phase(),
  line_cb_phase(),

  vert_intensities(),

  puheight(),
  rng(seed),

  tint_control(),
  color_control(),
  brightness_control(),
  contrast_control(),
  height_control(),
  width_control(),
  squish_control(),
  horiz_desync(),
  squeezebottom(),
  time_since_beginning(),

  flutter_horiz_desync(),
  shrinkpulse_probability(),
  rawRgbBuffer()
{
  this->shrinkpulse = -1;

  for (int i = 0; i < ANALOGTV_CV_MAX; i++)
  {
    int intensity = (int)(pow(i / 256.0, 0.8) * 65535.0); /* gamma correction */
    intensity = std::min(intensity, 65535);
    this->gamma_correction_table[i] = intensity >> 8;
  }
}


/*
  First generate the I and Q reference signals, which we'll multiply
  the input signal by to accomplish the demodulation. Normally they
  are shifted 33 degrees from the colorburst. I think this was convenient
  for inductor-capacitor-vacuum tube implementation.

  The tint control, FWIW, just adds a phase shift to the chroma signal,
  and the color control controls the amplitude.

  In text modes (colormode==0) the system disabled the color burst, and no
  color was detected by the monitor.

  freq_error gives a mismatch between the built-in oscillator and the
  TV's colorbust. Some II Plus machines seemed to occasionally get
  instability problems -- the crystal oscillator was a single
  transistor if I remember correctly -- and the frequency would vary
  enough that the tint would change across the width of the screen.
  The left side would be in correct tint because it had just gotten
  resynchronized with the color burst.

  If we're using a colormap, set it up.
*/
// analogtv_set_demod(analogtv *it) was removed

// analogtv_line_signature was removed

/* Here we model the analog circuitry of an NTSC television.
   Basically, it splits the signal into 3 signals: Y, I and Q. Y
   corresponds to luminance, and you get it by low-pass filtering the
   input signal to below 3.57 MHz.

   I and Q are the in-phase and quadrature components of the 3.57 MHz
   subcarrier. We get them by multiplying by cos(3.57 MHz*t) and
   sin(3.57 MHz*t), and low-pass filtering. Because the eye has less
   resolution in some colors than others, the I component gets
   low-pass filtered at 1.5 MHz and the Q at 0.5 MHz. The I component
   is approximately orange-blue, and Q is roughly purple-green. See
   http://www.ntsc-tv.com for details.

   We actually do an awful lot to the signal here. I suspect it would
   make sense to wrap them all up together by calculating impulse
   response and doing FFT convolutions.

*/

void AnalogTV::ntsc_to_yiq(const std::vector<float>& rx_signal, double cb_phase_line[4], unsigned int signal_offset, int start, int end,
                           std::vector<analogtv_yiq_s>& it_yiq) const
{
  enum {MAXDELAY=32};

  int phasecorr = signal_offset & 3;

  float multiq2[4];

  bool colormode;
  {
    double cb_i=(cb_phase_line[(2+phasecorr)&3]-
                 cb_phase_line[(0+phasecorr)&3])/16.0;
    double cb_q=(cb_phase_line[(3+phasecorr)&3]-
                 cb_phase_line[(1+phasecorr)&3])/16.0;

    colormode = (cb_i * cb_i + cb_q * cb_q) > 2.8;

    if (colormode)
    {
      multiq2[0] = float(cb_i * this->tint_i - cb_q * this->tint_q) * this->color_control;
      multiq2[1] = float(cb_q * this->tint_i + cb_i * this->tint_q) * this->color_control;
      multiq2[2] = -multiq2[0];
      multiq2[3] = -multiq2[1];
    }
  }

  //TODO: debug logs?
  // if (lineno==100)
  // {
  //   printf("multiq = [%0.3f %0.3f %0.3f %0.3f] ",
  //          this->multiq[60], this->multiq[61], this->multiq[62], this->multiq[63]);
  //   printf("it->line_cb_phase = [%0.3f %0.3f %0.3f %0.3f]\n",
  //          this->line_cb_phase[lineno][0], this->line_cb_phase[lineno][1],
  //          this->line_cb_phase[lineno][2], this->line_cb_phase[lineno][3]);
  //   printf("multiq2 = [%0.3f %0.3f %0.3f %0.3f]\n",
  //          multiq2[0],multiq2[1],multiq2[2],multiq2[3]);
  // }

  float delay[MAXDELAY] = {};
  int delayPtr = 0;

  assert(start >= 0);
  assert(end < ANALOGTV_PIC_LEN + 10);

  float brightadd = this->brightness_control * 100.0f - ANALOGTV_BLACK_LEVEL;

  for (int i = start; i < end; i++, delayPtr = (delayPtr + MAXDELAY - 1) % MAXDELAY)
  {
    /* Now filter them. These are infinite impulse response filters
       calculated by the script at
       http://www-users.cs.york.ac.uk/~fisher/mkfilter. This is
       fixed-point integer DSP, son. No place for wimps. We do it in
       integer because you can count on integer being faster on most
       CPUs. We care about speed because we need to recalculate every
       time we blink text, and when we spew random bytes into screen
       memory. This is roughly 16.16 fixed point arithmetic, but we
       scale some filter values up by a few bits to avoid some nasty
       precision errors. */

    /* Filter Y with a 4-pole low-pass Butterworth filter at 3.5 MHz
       with an extra zero at 3.5 MHz, from
       mkfilter -Bu -Lp -o 4 -a 2.1428571429e-01 0 -Z 2.5e-01 -l
       Delay about 2 */

    float sig = rx_signal[i + signal_offset];
    delay[(delayPtr + 0) % MAXDELAY] = sig * 0.0469904257251935f * this->agclevel;
    delay[(delayPtr + 8) % MAXDELAY] = +1.0f*(delay[(delayPtr + 6) % MAXDELAY] + delay[(delayPtr + 0) % MAXDELAY])
                                       +4.0f*(delay[(delayPtr + 5) % MAXDELAY] + delay[(delayPtr + 1) % MAXDELAY])
                                       +7.0f*(delay[(delayPtr + 4) % MAXDELAY] + delay[(delayPtr + 2) % MAXDELAY])
                                       +8.0f*(delay[(delayPtr + 3) % MAXDELAY])
                                       -0.0176648f * delay[(delayPtr + 12) % MAXDELAY]
                                       -0.4860288f * delay[(delayPtr + 10) % MAXDELAY];
    it_yiq[i].y = delay[(delayPtr + 8) % MAXDELAY] + brightadd;
  }

  if (colormode)
  {
    delayPtr = 0;
    for (int i = 0; i < MAXDELAY; i++) delay[i] = 0.0f;

    for (int i = start; i < end; i++, delayPtr = (delayPtr + MAXDELAY - 1) % MAXDELAY)
    {
      float sig = rx_signal[i + signal_offset];

      /* Filter I and Q with a 3-pole low-pass Butterworth filter at
         1.5 MHz with an extra zero at 3.5 MHz, from
         mkfilter -Bu -Lp -o 3 -a 1.0714285714e-01 0 -Z 2.5000000000e-01 -l
         Delay about 3.
      */

      delay[(delayPtr + 0) % MAXDELAY] = sig*multiq2[i&3] * 0.0833333333333f;
      it_yiq[i].i = delay[(delayPtr + 8) % MAXDELAY] =
                    +1.0f*(delay[(delayPtr + 5) % MAXDELAY] + delay[(delayPtr + 0) % MAXDELAY])
                    +3.0f*(delay[(delayPtr + 4) % MAXDELAY] + delay[(delayPtr + 1) % MAXDELAY])
                    +4.0f*(delay[(delayPtr + 3) % MAXDELAY] + delay[(delayPtr + 2) % MAXDELAY])
                    -0.3333333333f * delay[(delayPtr + 10) % MAXDELAY];

      delay[(delayPtr + 16) % MAXDELAY] = sig*multiq2[(i+3)&3] * 0.0833333333333f;
      it_yiq[i].q = delay[(delayPtr + 24) % MAXDELAY] =
                    +1.0f*(delay[(delayPtr + 16+5) % MAXDELAY] + delay[(delayPtr + 16+0) % MAXDELAY])
                    +3.0f*(delay[(delayPtr + 16+4) % MAXDELAY] + delay[(delayPtr + 16+1) % MAXDELAY])
                    +4.0f*(delay[(delayPtr + 16+3) % MAXDELAY] + delay[(delayPtr + 16+2) % MAXDELAY])
                    -0.3333333333f * delay[(delayPtr + 24+2) % MAXDELAY];
    }
  }
  else
  {
    for (int i = start; i < end; i++)
    {
      it_yiq[i].i = 0.f;
      it_yiq[i].q = 0.f;
    }
  }
}


void AnalogTV::sync(const std::vector<float>& rx_signal)
{
  float osc, filt;

/*  sp = this->rx_signal + lineno*ANALOGTV_H + cur_hsync;*/
  int vi;
  for (int i = -32*ANALOGTV_SCALE; i < 32*ANALOGTV_SCALE; i++)
  {
    vi = i;
    int lineno = (this->cur_vsync + i + ANALOGTV_V) % ANALOGTV_V;

    filt=0.0f;
    for (int j = 0; j < ANALOGTV_H; j += ANALOGTV_H/(16*ANALOGTV_SCALE))
    {
      filt += rx_signal[lineno * ANALOGTV_H + j];
    }
    filt *= this->agclevel;

    osc = (float)(ANALOGTV_V + i)/(float)ANALOGTV_V;

    if (osc >= 1.05f+0.0002f * filt)
      break;
  }
  this->cur_vsync = (this->cur_vsync + vi + ANALOGTV_V) % ANALOGTV_V;

  for (int lineno = 0; lineno < ANALOGTV_V; lineno++)
  {
    if (lineno > 5*ANALOGTV_SCALE && lineno < ANALOGTV_V - 3*ANALOGTV_SCALE)
    {
      /* ignore vsync interval */
      unsigned lineno2 = (lineno + this->cur_vsync + ANALOGTV_V) % ANALOGTV_V;
      if (!lineno2)
        lineno2 = ANALOGTV_V;

      int sidx = lineno2*ANALOGTV_H + this->cur_hsync;
      int hi;
      for (int i = -8*ANALOGTV_SCALE;  i < 8*ANALOGTV_SCALE; i++)
      {
        hi = i;
        osc = (float)(ANALOGTV_H + i) / (float)ANALOGTV_H;
        filt = ( rx_signal[sidx + i - 3] +
                 rx_signal[sidx + i - 2] +
                 rx_signal[sidx + i - 1] +
                 rx_signal[sidx + i - 0] ) * this->agclevel;

        if (osc >= 1.005f + 0.0001f*filt)
          break;
      }
      this->cur_hsync = (this->cur_hsync + hi + ANALOGTV_H) % ANALOGTV_H;
    }

    this->line_hsync[lineno]=(this->cur_hsync + ANALOGTV_PIC_START +
                            ANALOGTV_H) % ANALOGTV_H;

    /* Now look for the colorburst, which is a few cycles after the H
       sync pulse, and store its phase.
       The colorburst is 9 cycles long, and we look at the middle 5
       cycles.
    */

    if (lineno > 15*ANALOGTV_SCALE)
    {
      for (int i = ANALOGTV_CB_START + 8*ANALOGTV_SCALE; i < ANALOGTV_CB_START + (36-8)*ANALOGTV_SCALE; i++)
      {
        this->cb_phase[i&3] = this->cb_phase[i&3] * (1.0f - 1.0f/128.0f) +
                              rx_signal[lineno*ANALOGTV_H + (this->cur_hsync & ~3) + i] * this->agclevel * (1.0f/128.0f);
      }
    }

    {
      float tot=0.1f;
      float cbgain;

      for (int i = 0; i < 4; i++)
      {
        tot += (float)(this->cb_phase[i] * this->cb_phase[i]);
      }
      cbgain = 32.0f/sqrtf(tot);

      for (int i = 0; i < 4; i++)
      {
        this->line_cb_phase[lineno][i] = this->cb_phase[i]*cbgain;
      }
    }

    // printf("hs=%d cb=[%0.3f %0.3f %0.3f %0.3f]\n",
    //               cur_hsync,
    //               this->cb_phase[0], this->cb_phase[1],
    //               this->cb_phase[2], this->cb_phase[3]);

    /* if (ya_random()%2000==0) cur_hsync=ya_random()%ANALOGTV_H; */
  }
}

/*
  The point of this stuff is to ensure that when useheight is not a
  multiple of VISLINES so that TV scan lines map to different numbers
  of vertical screen pixels, the total brightness of each scan line
  remains the same.
  ANALOGTV_MAX_LINEHEIGHT corresponds to 2400 vertical pixels, beyond which
  it interpolates extra black lines.
 */

// AnalogTV::setup_levels was removed

static unsigned int rnd_seek(unsigned a, unsigned c, unsigned rnd, unsigned dist)
{
  unsigned int a1 = a, c1 = c;
  a = 1, c = 0;

  while(dist)
  {
    if(dist & 1)
    {
        a = (a * a1) & 0xffffffffu;
        c = (c1 + a1 * c) & 0xffffffffu;
    }

    a1 = (a1 * a1) & 0xffffffffu;
    c1 = (c1 + a1 * c1) & 0xffffffffu;

    dist >>= 1;
  }

  return a * rnd + c;
}


const unsigned int FASTRND_A = 1103515245;
const unsigned int FASTRND_C = 12345;

// generating uniform value from -range to range
float getUniformSymmetrical(unsigned int& fastrnd, float range)
{
  unsigned int fastrnd_offset = fastrnd - 0x7fffffff;
  float v = (fastrnd_offset <= INT_MAX ? (int)fastrnd_offset : -1 - (int)(UINT_MAX - fastrnd_offset)) * (range/(float)0x7fffffff);
  fastrnd = (fastrnd*FASTRND_A+FASTRND_C) & 0xffffffffu;

  return v;
}

void Receiver::init_signal(double noiselevel, unsigned start, unsigned end, unsigned randVal, std::vector<float>& rx_signal)
{
  unsigned int fastrnd = rnd_seek(FASTRND_A, FASTRND_C, randVal, start);

  float noiseSize = (float)(sqrt(noiselevel*150));

  float nm1 = getUniformSymmetrical(fastrnd, noiseSize);
  float nm2;
  for (uint32_t i = start; i < end; i++)
  {
    nm2 = nm1;
    nm1 = getUniformSymmetrical(fastrnd, noiseSize);
    rx_signal[i] = nm1 * nm2;
  }
}


void Receiver::transit_channels(const AnalogReception& rec, unsigned start, int skip, unsigned randVal, std::vector<float>& rx_signal)
{
  const signed char* signal = rec.input.sigMat[0];

  /* Do a big noisy transition. We can make the transition noise of
     high constant strength regardless of signal strength.

     There are two separate state machines. here, One is the noise
     process and the other is the

     We don't bother with the FIR filter here
  */

  unsigned int fastrnd = rnd_seek(FASTRND_A, FASTRND_C, randVal, start);

  const float noise_decay = 0.99995f;
  float noise_ampl = 1.3f * powf(noise_decay, (float)start);

  float level = (float)(rec.level);
  for (int i = start; i < skip + (int)start; i++)
  {
    float noise = getUniformSymmetrical(fastrnd, 50.f);

    int idx = (start + (unsigned)rec.ofs + i) % ANALOGTV_SIGNAL_LEN;
    rx_signal[i] += (float)(signal[idx]) * level * (1.0f - noise_ampl) + noise * noise_ampl;

    noise_ampl *= noise_decay;
  }
}


void Receiver::add_signal(const AnalogReception& rec, unsigned start, unsigned end, int skip, std::vector<float>& rx_signal)
{
  assert(((int)end - (int)start - skip) % 4 == 0);

  const signed char* signal = rec.input.sigMat[0];
  float level = (float)(rec.level);

  float dp[5];
  dp[0]=0.0;

  int sii = (start + (unsigned)rec.ofs + skip) % ANALOGTV_SIGNAL_LEN;
  for (int i = 1; i < 5; i++)
  {
    sii -= 4;
    if (sii < 0)
      sii += ANALOGTV_SIGNAL_LEN;
    dp[i] = (float)((int)(signal[sii + 0]) +
                    (int)(signal[sii + 1]) +
                    (int)(signal[sii + 2]) +
                    (int)(signal[sii + 3]));
  }

  float hfloss = (float)(rec.hfloss);
  for (int i = (int)start + skip; i < (int)end; i += 4)
  {
    float sig0,sig1,sig2,sig3,sigr;

    int sigIdx = (i + (int)(rec.ofs)) % ANALOGTV_SIGNAL_LEN;
    sig0 = (float) (signal[sigIdx + 0]);
    sig1 = (float) (signal[sigIdx + 1]);
    sig2 = (float) (signal[sigIdx + 2]);
    sig3 = (float) (signal[sigIdx + 3]);

    dp[0] = sig0 + sig1 + sig2 + sig3;

    /* Get the video out signal, and add some ghosting, typical of RF
       monitor cables. This corresponds to a pretty long cable, but
       looks right to me.
    */

    sigr = (float)(dp[1]*rec.ghostfir[0] + dp[2]*rec.ghostfir[1] +
                   dp[3]*rec.ghostfir[2] + dp[4]*rec.ghostfir[3]);
    dp[4]=dp[3]; dp[3]=dp[2]; dp[2]=dp[1]; dp[1]=dp[0];

    rx_signal[i + 0] += (sig0 + sigr + sig2 * hfloss) * level;
    rx_signal[i + 1] += (sig1 + sigr + sig3 * hfloss) * level;
    rx_signal[i + 2] += (sig2 + sigr + sig0 * hfloss) * level;
    rx_signal[i + 3] += (sig3 + sigr + sig1 * hfloss) * level;
  }
}

// AnalogTV::blast_imagerow was removed

void AnalogTV::parallel_for_get_raw_rgb(const cv::Range& range, const std::vector<float>& rx_signal)
{
  // from ANALOGTV_TOP to ANALOGTV_BOT
  for (int lineno = range.start; lineno < range.end; lineno++)
  {
    int slineno = lineno - ANALOGTV_TOP;

    cv::Vec3f* raw_rgb = this->rawRgbBuffer.ptr<cv::Vec3f>(slineno);

    unsigned signal_offset = ((lineno + this->cur_vsync+ANALOGTV_V) % ANALOGTV_V) * ANALOGTV_H +
                             this->line_hsync[lineno];

    float bloomthisrow = std::clamp(-10.0f * this->crtload[lineno], -10.f, 2.0f);

    const int desync_shift = 16;
    float shiftthisrow = (slineno < desync_shift) ? this->horiz_desync * (expf(-0.17f * slineno) * (0.7f + cosf(slineno*0.6f))) : 0.f;

    float viswidth = ANALOGTV_PIC_LEN * 0.79f - 5.0f * bloomthisrow;
    float middle = ANALOGTV_PIC_LEN/2 - shiftthisrow;

    float scanwidth = this->width_control * puramp(this->time_since_beginning, 0.5f, 0.3f, 1.0f);

    int scw = std::min(this->usewidth, (int)(this->usewidth * scanwidth));

    int scl = this->usewidth/2 - scw/2;
    int scr = this->usewidth/2 + scw/2;

    int pixrate = (int)((viswidth*65536.0f*1.0f)/this->usewidth/scanwidth);
    int scanstart_i = (int)((middle-viswidth*0.5f)*65536.0f);
    int scanend_i = (ANALOGTV_PIC_LEN-1)*65536;
    int squishright_i = (int)((middle+viswidth*(0.25f + 0.25f * puramp(this->time_since_beginning, 2.0f, 0.0f, 1.1f) - this->squish_control)) *65536.0f);
    int squishdiv = this->usewidth/15;

    assert(scanstart_i>=0);

    // printf("scan %d: %0.3f %0.3f %0.3f scl=%d scr=%d scw=%d\n",
    //                 lineno,
    //                 scanstart_i/65536.0f,
    //                 squishright_i/65536.0f,
    //                 scanend_i/65536.0f,
    //                 scl,scr,scw);

    std::vector<analogtv_yiq_s> yiq(ANALOGTV_PIC_LEN + 10);
    this->ntsc_to_yiq(rx_signal, this->line_cb_phase[lineno], signal_offset, (scanstart_i>>16)-10, (scanend_i>>16)+10, yiq);

    // 1024 scaling for gamma correction table
    float pixbright = this->contrast_control * puramp(this->time_since_beginning, 1.0f, 0.0f, 1.0f) / (0.5f+0.5f*this->puheight) * 1024.0f/100.0f;
    int pixmultinc = pixrate;
    int i = scanstart_i;
    int rrpIdx = scl;
    while (i < 0 && rrpIdx != scr)
    {
      raw_rgb[rrpIdx] = {};
      i+=pixmultinc;
      rrpIdx++;
    }
    while (i < scanend_i && rrpIdx != scr)
    {
      float pixfrac=(i&0xffff)/65536.0f;
      float invpixfrac=1.0f-pixfrac;
      int pati=i>>16;
 
      float interpy = yiq[pati].y*invpixfrac + yiq[pati+1].y*pixfrac;
      float interpi = yiq[pati].i*invpixfrac + yiq[pati+1].i*pixfrac;
      float interpq = yiq[pati].q*invpixfrac + yiq[pati+1].q*pixfrac;

      /*
        According to the NTSC spec, Y,I,Q are generated as:

        y=0.30 r + 0.59 g + 0.11 b
        i=0.60 r - 0.28 g - 0.32 b
        q=0.21 r - 0.52 g + 0.31 b

        So if you invert the implied 3x3 matrix you get what standard
        televisions implement with a bunch of resistors (or directly in the
        CRT -- don't ask):

        r = y + 0.948 i + 0.624 q
        g = y - 0.276 i - 0.639 q
        b = y - 1.105 i + 1.729 q
      */

      cv::Vec3f rgb = cv::Vec3f::all(interpy) + cv::Vec3f{0.948f, -0.276f, -1.105f}*interpi + cv::Vec3f{0.624f, -0.639f, 1.729f}*interpq;
      rgb *= pixbright;
      rgb[0] = std::max(rgb[0], 0.0f);
      rgb[1] = std::max(rgb[1], 0.0f);
      rgb[2] = std::max(rgb[2], 0.0f);
      raw_rgb[rrpIdx] = rgb;

      if (i>=squishright_i)
      {
        pixmultinc += pixmultinc/squishdiv;
        pixbright += pixbright/squishdiv/2;
      }
      i+=pixmultinc;
      rrpIdx++;
    }
    while (rrpIdx != scr)
    {
      raw_rgb[rrpIdx] = {};
      rrpIdx++;
    }
  }
}


Receiver::Receiver(uint64_t seed):
  rng(seed),
  channel_change_cycles()
{ }


void Receiver::receive(double noiselevel, bool switchChannel, const std::vector<AnalogReception>& receptions, std::vector<float>& signalVec)
{
  // just for the case if it wasn't initialized properly
  signalVec.resize(ANALOGTV_SIGNAL_LEN + 2*ANALOGTV_H);

  unsigned randVal0 = this->rng();
  unsigned randVal1 = this->rng();

  int channelChangeCycles = this->channel_change_cycles;

  assert (ANALOGTV_SIGNAL_LEN % 4 == 0);
  auto loop = [&receptions, &signalVec, noiselevel, switchChannel, channelChangeCycles, randVal0, randVal1](const cv::Range& r)
  {
    unsigned start  = r.start;
    unsigned finish = r.end;

    // align it by 4 for ghost FIR processing
    start  &= ~3;
    finish &= ~3;

    while(start != finish)
    {
      /* Work on 8 KB blocks; these should fit in L1. */
      /* (Though it doesn't seem to help much on my system.) */
      unsigned end = std::min(start + 2048, finish);

      Receiver::init_signal(noiselevel, start, end, randVal0, signalVec);

      for (uint32_t i = 0; i < receptions.size(); ++i)
      {
        /* Sometimes start > ec. */
        int ec = (!i && switchChannel) ? channelChangeCycles : 0;

        int skip = ((int)start >= ec) ? 0 : std::min(ec, (int)end) - start;

        if (skip > 0)
        {
          Receiver::transit_channels(receptions[i], start, skip, randVal1, signalVec);
        }
        
        Receiver::add_signal(receptions[i], start, end, skip, signalVec);
      }

      start = end;
    }
  };
  cv::parallel_for_(cv::Range(0, ANALOGTV_SIGNAL_LEN), loop);

  /* rx_signal has an extra 2 lines at the end, where we copy the
     first 2 lines so we can index into it while only worrying about
     wraparound on a per-line level */
  std::copy(signalVec.begin(), signalVec.begin() + (2*ANALOGTV_H),
            signalVec.begin() + ANALOGTV_SIGNAL_LEN);
}


double Receiver::get_rx_signal_level(double noiselevel, const std::vector<AnalogReception>& receptions)
{
  double rx_signal_level = noiselevel;
  for (int i = 0; i < (int)receptions.size(); ++i)
  {
    const AnalogReception& rec = receptions[i];
    double level = rec.level;

    rx_signal_level = sqrt(rx_signal_level * rx_signal_level +
           (level * level * (1.0 + 4.0*(rec.ghostfir[0] + rec.ghostfir[1] +
                                        rec.ghostfir[2] + rec.ghostfir[3]))));

    /* duplicate the first line into the Nth line to ease wraparound computation */
    // this is done at input signal generation
    //rec.input.sigMat.row(0).copyTo(rec.input.sigMat.row(ANALOGTV_V));
  }

  return rx_signal_level;
}


void AnalogTV::set_knobs(const Knobs& knobs)
{
    this->tint_control  = (float)(knobs.tint);
    this->color_control = (float)(knobs.color);

    this->brightness_control = (float)(knobs.brightness);
    this->contrast_control   = (float)(knobs.contrast);
    this->height_control = (float)(knobs.height);
    this->width_control  = (float)(knobs.width);
    this->squish_control = (float)(knobs.squish);

    this->time_since_beginning = (float)(knobs.timeSinceStart);

    this->shrinkpulse_probability = (float)(knobs.shrinkpulseProbability);

    this->horiz_desync  = (float)(knobs.horizontalDesync);
    this->squeezebottom = (float)(knobs.squeezeBottom);

    this->flutter_horiz_desync = knobs.useFlutterHorizontalDesync;
}


class RationalPulse
{
public:
    // T > 0 is the period, c >= 0 controls the dip width
    RationalPulse(double T, double c, double phase)
        : T_(T), c_(c), phase_(phase),
          r_(std::hypot(1.0, c)),
          sum_(r_ + c),
          m_(1.0 / sum_),
          mean_(r_ / sum_)
    { }

    double operator()(double t) const
    {
        const double s = std::sin(M_PI * std::remainder(t - phase_, T_) / T_);
        const double s2 = s * s;
        const double den = c_ * c_ + s2;
        return den > 0.0 ? r_ * r_ * s2 / den : 0.0;
    }

    double integral(double t0, double t1) const
    {
        return mean_ * (t1 - t0) - (periodic(t1 - phase_) - periodic(t0 - phase_));
    }

private:
    double periodic(double t) const
    {
        const double phi = 2.0 * M_PI * std::remainder(t, T_) / T_;
        const double angle = std::atan2(m_ * std::sin(phi),
                                        sum_ - m_ * std::cos(phi));
        return T_ / M_PI * c_ * r_ * angle;
    }

    double T_, c_, phase_, r_, sum_, m_, mean_;
};


static std::array<float, 8> lanczos4Weights(double position)
{
  const double fraction = position - std::floor(position);
  std::array<float, 8> weights;
  double sum = 0.0;
  for (int i = 0; i < 8; ++i)
  {
    const double distance = fraction + 3.0 - i;
    double weight = 0.0;
    if (std::abs(distance) < 1e-12)
    {
      weight = 1.0;
    }
    else if (std::abs(distance) < 4.0)
    {
      weight = std::sin(M_PI * distance) *
               std::sin(M_PI * distance / 4.0) /
               (M_PI * M_PI * distance * distance / 4.0);
    }
    weights[i] = static_cast<float>(weight);
    sum += weight;
  }
  for (float& weight : weights)
  {
    weight = static_cast<float>(weight / sum);
  }
  return weights;
}


void AnalogTV::draw_signal(const std::vector<float>& rx_signal, double rx_signal_level, cv::Mat4b outBuffer)
{
  auto start_time = std::chrono::high_resolution_clock::now();

  outBuffer.setZero();

  this->puheight = puramp(this->time_since_beginning, 2.0, 1.0, 1.3f) * this->height_control * (1.125f - 0.125f * puramp(this->time_since_beginning, 2.0, 2.0, 1.1f));

  double line_height = this->puheight * (double)this->useheight/(double)ANALOGTV_VISLINES;
  if (line_height <= 0.0)
  {
    return;
  }

  cv::Mat4b image;

  /*
    Subtle change: overall_bot was the bottom of the last scan line. Now it's
    the top of the next-after-the-last scan line. This is the same until
    the y-dimension is > 2400, note ANALOGTV_MAX_LINEHEIGHT.
  */

  int overall_top = (int)(this->useheight*(1-this->puheight)/2);
  int overall_bot = (int)(this->useheight*(1+this->puheight)/2);

  overall_top = std::max(overall_top, 0);
  overall_bot = std::min(overall_bot, this->useheight);

  // Select the visible part of the output buffer.
  if (overall_bot > overall_top)
  {
    int screen_xo = ( this->outWidth  - this->usewidth  )/2;
    int screen_yo = ( this->outHeight - this->useheight )/2;

    int w = this->usewidth;
    if (screen_xo < 0)
    {
      w += screen_xo;
      screen_xo = 0;
    }
    w = std::min(w, std::min(this->outWidth - screen_xo, this->usewidth));

    int h = overall_bot - overall_top;
    screen_yo += overall_top;
    if (screen_yo < 0)
    {
      h += screen_yo;
      overall_top -= screen_yo;
      screen_yo = 0;
    }
    h = std::min(h, std::min(this->outHeight - screen_yo, this->useheight - overall_top));
    if (w <= 0 || h <= 0)
      return;

    image = outBuffer(cv::Rect(screen_xo, screen_yo, w, h));
  }
  else
  {
    return;
  }

  auto create_image_time = std::chrono::high_resolution_clock::now();

  if (this->flutter_horiz_desync)
  {
    /* Horizontal sync during vertical sync instability. */
    this->horiz_desync += (float)(-0.10*(this->horiz_desync-3.0) +
                                  this->rng.uniform(-0x80, 0x80) *
                                  this->rng.uniform(-0x80, 0x80) *
                                  this->rng.uniform(-0x80, 0x80) * 0.000001);
  }

  /* let's leave it to process shrinkpulse */
  if (this->rng() % 100 < this->shrinkpulse_probability * 100)
  {
    this->shrinkpulse = this->rng() % ANALOGTV_V;
  }

  if (std::abs(rx_signal_level) > std::numeric_limits<double>::epsilon())
  {
    this->agclevel = (float)(1.0/rx_signal_level);
  }

  this->sync(rx_signal);

  auto sync_time = std::chrono::high_resolution_clock::now();

  double baseload = 0.5;
  /* if (this->hashnoise_on) baseload=0.5; */

  /*bigloadchange=1;
    drawcount=0;*/
  this->crtload[ANALOGTV_TOP-1] = (float)(baseload);

  this->vert_intensities.resize(this->useheight);
  //TODO: make it a param
  double line_sharpness = 1.0; // 0.1;
  double line_phase = (this->useheight / 2.0) * (1.0 - this->puheight);
  RationalPulse lines {line_height, line_sharpness, line_phase};
  for (int i = 0; i < this->useheight; i++)
  {
    // imitates old behavior of leveltable:
    // static const double levelfac[3] = {-7.5, 5.5, 24.5};
    // this->leveltable[height][i].value = (40.0 + levelfac[this->leveltable[height][i].index] * puramp(this->time_since_beginning, 3.0, 6.0, 1.0)) / 256.0;
    double integral = lines.integral(i, (i + 1));
    this->vert_intensities[i] = (float)(((40.0 - 7.5) + 32.0 * integral * puramp(this->time_since_beginning, 3.0, 6.0, 1.0)) / 256.0);
  }

  auto vert_intensities_time = std::chrono::high_resolution_clock::now();

  /* calculate tint once per frame */
  /* Christopher Mosher argues that this should use 33 degress instead of
     103 degrees, and then TVTint should default to 0 in analogtv.h and
     all relevant XML files. But that makes all the colors go really green
     and saturated, so apparently that's not right.  -- jwz, Nov 2020.
   */
  this->tint_i = (float)(-cos((103 + this->tint_control)*M_PI/180));
  this->tint_q = (float)( sin((103 + this->tint_control)*M_PI/180));

  //TODO: make it an external param
  const bool useLanczos4 = true;
  int half_line = ANALOGTV_TOP + ANALOGTV_VISLINES / 2;
  int first_line = half_line - (line_height > 0 ? ((std::floor(this->useheight / 2) + 1) / line_height + 1) : 0);
  int last_line  = half_line + (line_height > 0 ? (std::ceil((std::ceil(this->useheight / 2) + 1) / line_height)) : 0);
  first_line = std::max(first_line, (int)ANALOGTV_TOP);
  last_line = std::min(last_line, (int)ANALOGTV_BOT);
  if (useLanczos4)
  {
    first_line = std::max(first_line - 4, (int)ANALOGTV_TOP);
    last_line = std::min(last_line + 4, (int)ANALOGTV_BOT);
  }

  for (int lineno = first_line; lineno < last_line; lineno++)
  {
    if (lineno == this->shrinkpulse)
    {
      baseload += 0.4;
      /*bigloadchange=1;*/
      this->shrinkpulse=-1;
    }

    /*
      Interpolate the 600-dotclock line into however many horizontal
      screen pixels we're using, and convert to RGB.

      We add some 'bloom', variations in the horizontal scan width with
      the amount of brightness, extremely common on period TV sets. They
      had a single oscillator which generated both the horizontal scan and
      (during the horizontal retrace interval) the high voltage for the
      electron beam. More brightness meant more load on the oscillator,
      which caused an decrease in horizontal deflection. Look for
      (bloomthisrow).

      Also, the A2 did a bad job of generating horizontal sync pulses
      during the vertical blanking interval. This, and the fact that the
      horizontal frequency was a bit off meant that TVs usually went a bit
      out of sync during the vertical retrace, and the top of the screen
      would be bent a bit to the left or right. Look for (shiftthisrow).

      We also add a teeny bit of left overscan, just enough to be
      annoying, but you can still read the left column of text.

      We also simulate compression & brightening on the right side of the
      screen. Most TVs do this, but you don't notice because they overscan
      so it's off the right edge of the CRT. But the A2 video system used
      so much of the horizontal scan line that you had to crank the
      horizontal width down in order to not lose the right few characters,
      and you'd see the compression on the right edge. Associated with
      compression is brightening; since the electron beam was scanning
      slower, the same drive signal hit the phosphor harder. Look for
      (squishright_i) and (squishdiv).
    */

    unsigned signal_offset = ((lineno + this->cur_vsync+ANALOGTV_V) % ANALOGTV_V) * ANALOGTV_H +
                             this->line_hsync[lineno];
    
    /* This used to be an int, I suspect by mistake. - Dave */
    float totsignal = 0;
    for (uint32_t i = signal_offset; i < (signal_offset + ANALOGTV_PIC_LEN); i++)
    {
      totsignal += rx_signal[i];
    }
    totsignal *= this->agclevel;

    const int squeeze_bottom_line = (int)(ANALOGTV_VISLINES * 0.92);
    int slineno = lineno - ANALOGTV_TOP;
    float squeeze = slineno > squeeze_bottom_line ? (slineno - squeeze_bottom_line)*(lineno - squeeze_bottom_line)*0.001f * this->squeezebottom
                      : 0.0f;

    float ncl = 0.95f * this->crtload[lineno-1] +
                0.05f*((float)(baseload) + (totsignal-30000)/100000.0f + squeeze);
    /*diff = ncl - this->crtload[lineno];*/
    /*bigloadchange = (diff>0.01 || diff<-0.01);*/
    this->crtload[lineno]=ncl;
  }

  auto crt_load_time = std::chrono::high_resolution_clock::now();
  
  this->rawRgbBuffer.setTo(cv::Scalar::all(0));

  cv::parallel_for_(cv::Range(first_line, last_line), [this, &rx_signal](const cv::Range& r)
  {
    this->parallel_for_get_raw_rgb(r, rx_signal);
  });

  auto get_raw_rgb_time = std::chrono::high_resolution_clock::now();

  auto parallel_for_rays_to_crt = [this, overall_top, first_line, last_line,
                                   &image, line_height, line_phase, useLanczos4]
                                  (const cv::Range& r)
  {
    for (int y = overall_top + r.start; y < overall_top + r.end; y++)
    {
      double line_position = (y - (this->useheight / 2.0) * (1.0 - this->puheight)) / line_height;
      if (line_position < 0.0 || line_position >= ANALOGTV_VISLINES)
        continue;

      int lineno = ANALOGTV_TOP + static_cast<int>(line_position);
      if (lineno < first_line || lineno >= last_line)
        continue;

      const cv::Vec3f *raw_rgb = this->rawRgbBuffer.ptr<cv::Vec3f>(lineno - ANALOGTV_TOP);
      cv::Vec4b *rowdata = image[y - overall_top];
      double vert_intensity = this->vert_intensities[y];
      std::array<float, 8> weights {};
      std::array<const cv::Vec3f*, 8> source_rows {};
      if (useLanczos4)
      {
        double source_y = std::clamp((y + 0.5 - line_phase) / line_height - 0.5,
                                    double(first_line - ANALOGTV_TOP - 4),
                                    double(last_line - ANALOGTV_TOP + 3));
        int first_source = static_cast<int>(std::floor(source_y)) - 3;
        weights = lanczos4Weights(source_y);
        for (int i = 0; i < 8; ++i)
        {
          int source_row = std::clamp(first_source + i, first_line - ANALOGTV_TOP, last_line - ANALOGTV_TOP - 1);
          source_rows[i] = this->rawRgbBuffer.ptr<cv::Vec3f>(source_row);
        }
      }

      for (int j = 0; j < image.cols; j++)
      {
        cv::Vec3f val;
        if (useLanczos4)
        {
          val = cv::Vec3f(0, 0, 0);
          for (int i = 0; i < 8; ++i)
          {
            val += source_rows[i][j] * weights[i];
          }
        }
        else
        {
          val = raw_rgb[j];
        }

        cv::Vec4i rgb;
        for (int k = 0; k < 3; k++)
        {
          rgb[k] = this->gamma_correction_table[std::clamp(int(val[k] * vert_intensity), 0, ANALOGTV_CV_MAX-1)];
        }

        cv::Vec4b v((unsigned char) rgb[2], (unsigned char) rgb[1], (unsigned char) rgb[0], 255);

        rowdata[j] = v;
      }
    }
  };

  cv::parallel_for_(cv::Range(0, image.rows), parallel_for_rays_to_crt);

  auto draw_signal_time = std::chrono::high_resolution_clock::now();

  auto milliseconds = [](auto duration)
  {
    return std::chrono::duration<double, std::milli>(duration).count();
  };

  atv::Log::write(3, cv::format(
    "draw_signal (ms): image=%.3f sync=%.3f vertical=%.3f crt_load=%.3f raw_rgb=%.3f render=%.3f total=%.3f",
    milliseconds(create_image_time - start_time),
    milliseconds(sync_time - create_image_time),
    milliseconds(vert_intensities_time - sync_time),
    milliseconds(crt_load_time - vert_intensities_time),
    milliseconds(get_raw_rgb_time - crt_load_time),
    milliseconds(draw_signal_time - get_raw_rgb_time),
    milliseconds(draw_signal_time - start_time)));
}


void AnalogReception::update(cv::RNG& rng)
{
  this->ofs += this->freqerr;

  if (this->multipath > 0.0)
  {
    for (int i=0; i<ANALOGTV_GHOSTFIR_LEN; i++)
    {
      this->ghostfir2[i] += -(this->ghostfir2[i]/16.0) + this->multipath * rng.uniform(-0.01, 0.01);
    }
    if (rng() % 20 == 0)
    {
      this->ghostfir2[rng() % ANALOGTV_GHOSTFIR_LEN] = this->multipath * rng.uniform(-0.04, 0.04);
    }
    for (int i=0; i<ANALOGTV_GHOSTFIR_LEN; i++)
    {
      this->ghostfir[i] = 0.8*this->ghostfir[i] + 0.2*this->ghostfir2[i];
    }

    if (this->hfloss_enable)
    {
      this->hfloss2 += -(this->hfloss2/16.0) + this->multipath * rng.uniform(-0.04, 0.04);
      this->hfloss = 0.5*this->hfloss + 0.5*this->hfloss2;
    }
  }
  else
  {
    for (int i=0; i<ANALOGTV_GHOSTFIR_LEN; i++)
    {
      this->ghostfir[i] = (i>=ANALOGTV_GHOSTFIR_LEN/2) ? ((i&1) ? +0.04 : -0.08) /ANALOGTV_GHOSTFIR_LEN : 0.0;
    }
  }
}


SetTopBox::SetTopBox(uint64_t seed, int outWidth, int outHeight):
  tv(seed), receiver(seed), rxSignal(ANALOGTV_SIGNAL_LEN + 2*ANALOGTV_H), outBuffer(outHeight, outWidth)
{
  this->tv.configureSize(outWidth, outHeight);
}


void SetTopBox::setKnobs(const Knobs& knobs)
{
  this->tv.set_knobs(knobs);
  this->receiver.channel_change_cycles = knobs.channelChangeCycles;
}


void SetTopBox::resize(int outWidth, int outHeight)
{
  this->tv.configureSize(outWidth, outHeight);
  this->outBuffer.create(outHeight, outWidth);
}


cv::Mat4b SetTopBox::draw(double noiselevel, bool switchChannel, const std::vector<AnalogReception>& receptions)
{
  this->receiver.receive(noiselevel, switchChannel, receptions, this->rxSignal);
  double rxSignalLevel = atv::Receiver::get_rx_signal_level(noiselevel, receptions);
  this->tv.draw_signal(this->rxSignal, rxSignalLevel, this->outBuffer);

  return this->outBuffer;
}

} // ::atv
