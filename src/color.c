/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (C) 2026 hp5400scan contributors
 *
 * ICC input profiles (lcms2) and sRGB tagging for written images.
 */
#include "color.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

#include <windows.h>

#include "image_transform.h"
#include "log.h"

#ifdef HP5400_HAVE_LCMS2
#include <lcms2.h>
#endif

static int g_active;
static char g_profile[512];

static const char *base_name(const char *path)
{
    const char *slash = strrchr(path, '\\');
    const char *slash2 = strrchr(path, '/');
    if (slash2 > slash) {
        slash = slash2;
    }
    return slash ? slash + 1 : path;
}

static int replace_file(const char *tmp, const char *dst)
{
    if (MoveFileExA(tmp, dst, MOVEFILE_REPLACE_EXISTING |
                                 MOVEFILE_WRITE_THROUGH)) {
        return 0;
    }
    LOG_ERROR("cannot replace %s (error %lu)", dst,
              (unsigned long)GetLastError());
    remove(tmp);
    return -1;
}

static int copy_rest(FILE *in, FILE *out)
{
    unsigned char buf[65536];
    size_t n;

    while ((n = fread(buf, 1, sizeof(buf), in)) > 0) {
        if (fwrite(buf, 1, n, out) != n) {
            return -1;
        }
    }
    return ferror(in) ? -1 : 0;
}

/* ---------------- PNG sRGB chunk injection ---------------- */

static unsigned long crc_table[256];
static int crc_ready;

static void crc_init(void)
{
    for (unsigned long n = 0; n < 256; ++n) {
        unsigned long c = n;
        for (int k = 0; k < 8; ++k) {
            c = (c & 1) ? 0xEDB88320UL ^ (c >> 1) : (c >> 1);
        }
        crc_table[n] = c;
    }
    crc_ready = 1;
}

static unsigned long crc_update(unsigned long crc, const unsigned char *buf,
                                size_t len)
{
    if (!crc_ready) {
        crc_init();
    }
    for (size_t i = 0; i < len; ++i) {
        crc = crc_table[(crc ^ buf[i]) & 0xFF] ^ (crc >> 8);
    }
    return crc;
}

static void put_be32(unsigned char *p, unsigned long v)
{
    p[0] = (unsigned char)(v >> 24);
    p[1] = (unsigned char)(v >> 16);
    p[2] = (unsigned char)(v >> 8);
    p[3] = (unsigned char)v;
}

static int write_chunk(FILE *f, const char *type, const unsigned char *data,
                       unsigned long len)
{
    unsigned char hdr[8];
    unsigned char crc_bytes[4];
    unsigned long crc;

    put_be32(hdr, len);
    memcpy(hdr + 4, type, 4);
    if (fwrite(hdr, 1, 8, f) != 8) {
        return -1;
    }
    if (len && fwrite(data, 1, len, f) != len) {
        return -1;
    }
    crc = crc_update(0xFFFFFFFFUL, (const unsigned char *)type, 4);
    if (len) {
        crc = crc_update(crc, data, len);
    }
    crc ^= 0xFFFFFFFFUL;
    put_be32(crc_bytes, crc);
    return fwrite(crc_bytes, 1, 4, f) == 4 ? 0 : -1;
}

static int png_tag(const char *path)
{
    static const unsigned char signature[8] =
        { 0x89, 'P', 'N', 'G', '\r', '\n', 0x1A, '\n' };
    FILE *in;
    FILE *out;
    unsigned char sig[8];
    unsigned char hdr[8];
    unsigned char *ihdr = NULL;
    unsigned char data[32];
    char tmp[1024];
    unsigned long len;
    int rc = -1;

    in = fopen(path, "rb");
    if (!in) {
        return -1;
    }
    if (fread(sig, 1, 8, in) != 8 || memcmp(sig, signature, 8) != 0 ||
        fread(hdr, 1, 8, in) != 8 || memcmp(hdr + 4, "IHDR", 4) != 0) {
        fclose(in);
        return -1;
    }
    len = ((unsigned long)hdr[0] << 24) | ((unsigned long)hdr[1] << 16) |
          ((unsigned long)hdr[2] << 8) | hdr[3];
    if (len > 64) {
        fclose(in);
        return -1;
    }
    ihdr = (unsigned char *)malloc(len + 4);
    if (!ihdr || fread(ihdr, 1, len + 4, in) != len + 4) {
        free(ihdr);
        fclose(in);
        return -1;
    }
    snprintf(tmp, sizeof(tmp), "%s.tmp", path);
    out = fopen(tmp, "wb");
    if (!out) {
        free(ihdr);
        fclose(in);
        return -1;
    }

    if (fwrite(signature, 1, 8, out) == 8 &&
        fwrite(hdr, 1, 8, out) == 8 &&
        fwrite(ihdr, 1, len + 4, out) == len + 4) {
        data[0] = 0; /* perceptual rendering intent */
        if (write_chunk(out, "sRGB", data, 1) == 0) {
            put_be32(data, 45455UL);
            if (write_chunk(out, "gAMA", data, 4) == 0) {
                static const unsigned long chrm[8] = {
                    31270, 32900, 64000, 33000, 30000, 60000, 15000, 6000
                };
                for (int i = 0; i < 8; ++i) {
                    put_be32(data + i * 4, chrm[i]);
                }
                if (write_chunk(out, "cHRM", data, 32) == 0 &&
                    copy_rest(in, out) == 0) {
                    rc = 0;
                }
            }
        }
    }

    free(ihdr);
    fclose(in);
    fclose(out);
    if (rc != 0) {
        remove(tmp);
        return -1;
    }
    return replace_file(tmp, path);
}

/* ---------------- JPEG APP2 (ICC) injection ---------------- */

#ifdef HP5400_HAVE_LCMS2
static int jpeg_tag(const char *path)
{
    FILE *in;
    FILE *out;
    unsigned char soi[2];
    char tmp[1024];
    cmsHPROFILE srgb;
    cmsUInt32Number size = 0;
    unsigned char *profile = NULL;
    unsigned int payload;
    unsigned char hdr[4];
    int rc = -1;

    in = fopen(path, "rb");
    if (!in) {
        return -1;
    }
    if (fread(soi, 1, 2, in) != 2 || soi[0] != 0xFF || soi[1] != 0xD8) {
        fclose(in);
        return -1;
    }

    srgb = cmsCreate_sRGBProfile();
    if (!srgb || !cmsSaveProfileToMem(srgb, NULL, &size) || size == 0 ||
        size > 65000) {
        LOG_WARN("cannot serialise sRGB profile for %s", path);
        if (srgb) {
            cmsCloseProfile(srgb);
        }
        fclose(in);
        return 0;
    }
    profile = (unsigned char *)malloc(size);
    if (!profile || !cmsSaveProfileToMem(srgb, profile, &size)) {
        free(profile);
        cmsCloseProfile(srgb);
        fclose(in);
        return 0;
    }
    cmsCloseProfile(srgb);

    snprintf(tmp, sizeof(tmp), "%s.tmp", path);
    out = fopen(tmp, "wb");
    if (!out) {
        free(profile);
        fclose(in);
        return -1;
    }

    payload = 2 + 12 + 2 + (unsigned int)size;
    hdr[0] = 0xFF;
    hdr[1] = 0xE2;
    hdr[2] = (unsigned char)(payload >> 8);
    hdr[3] = (unsigned char)(payload & 0xFF);

    if (fwrite(soi, 1, 2, out) == 2 &&
        fwrite(hdr, 1, 4, out) == 4 &&
        fwrite("ICC_PROFILE\0", 1, 12, out) == 12 &&
        fputc(1, out) != EOF && fputc(1, out) != EOF &&
        fwrite(profile, 1, size, out) == size &&
        copy_rest(in, out) == 0) {
        rc = 0;
    }

    free(profile);
    fclose(in);
    fclose(out);
    if (rc != 0) {
        remove(tmp);
        return -1;
    }
    return replace_file(tmp, path);
}
#else
static int jpeg_tag(const char *path)
{
    (void)path;
    LOG_WARN("JPEG sRGB tag skipped: build without lcms2");
    return 0;
}
#endif

int color_tag_srgb(const char *path)
{
    const char *dot;

    if (!path || !*path) {
        return 0;
    }
    dot = strrchr(path, '.');
    if (!dot) {
        return 0;
    }
    if (_stricmp(dot, ".png") == 0) {
        return png_tag(path);
    }
    if (_stricmp(dot, ".jpg") == 0 || _stricmp(dot, ".jpeg") == 0) {
        return jpeg_tag(path);
    }
    return 0;
}


/* ---------------- ICC input transform ---------------- */

#ifdef HP5400_HAVE_LCMS2

static cmsHTRANSFORM g_transform;
static cmsHPROFILE g_in_profile;
static cmsHPROFILE g_out_profile;

static cmsUInt32Number cms_intent(int intent)
{
    switch (intent) {
    case 0: return INTENT_PERCEPTUAL;
    case 2: return INTENT_SATURATION;
    case 3: return INTENT_ABSOLUTE_COLORIMETRIC;
    default: return INTENT_RELATIVE_COLORIMETRIC;
    }
}

int color_available(void)
{
    return 1;
}

int color_begin(const char *icc_path, int intent)
{
    cmsUInt32Number flags = 0;

    color_end();
    g_profile[0] = '\0';
    if (!icc_path || !*icc_path) {
        return 0;
    }

    g_in_profile = cmsOpenProfileFromFile(icc_path, "r");
    if (!g_in_profile) {
        LOG_ERROR("cannot open ICC profile: %s", icc_path);
        return -1;
    }
    if (cmsGetColorSpace(g_in_profile) != cmsSigRgbData) {
        LOG_ERROR("ICC profile is not an RGB profile: %s", icc_path);
        cmsCloseProfile(g_in_profile);
        g_in_profile = NULL;
        return -1;
    }

    g_out_profile = cmsCreate_sRGBProfile();
    if (!g_out_profile) {
        LOG_ERROR("cannot create sRGB profile");
        cmsCloseProfile(g_in_profile);
        g_in_profile = NULL;
        return -1;
    }

    if (intent == 1) {
        flags = cmsFLAGS_BLACKPOINTCOMPENSATION;
    }
    g_transform = cmsCreateTransform(g_in_profile, TYPE_RGB_8,
                                     g_out_profile, TYPE_RGB_8,
                                     cms_intent(intent), flags);
    if (!g_transform) {
        LOG_ERROR("cannot create ICC transform for %s", icc_path);
        cmsCloseProfile(g_out_profile);
        cmsCloseProfile(g_in_profile);
        g_out_profile = NULL;
        g_in_profile = NULL;
        return -1;
    }

    snprintf(g_profile, sizeof(g_profile), "%s", base_name(icc_path));
    g_active = 1;
    LOG_INFO("ICC: %s (intent=%d, curves off)", g_profile, intent);
    return 0;
}

void color_apply_line(unsigned char *rgb, int len)
{
    if (!g_active || !g_transform || !rgb || len < 3) {
        return;
    }
    cmsDoTransform(g_transform, rgb, rgb, (cmsUInt32Number)(len / 3));
}

void color_end(void)
{
    if (g_transform) {
        cmsDeleteTransform(g_transform);
        g_transform = NULL;
    }
    if (g_out_profile) {
        cmsCloseProfile(g_out_profile);
        g_out_profile = NULL;
    }
    if (g_in_profile) {
        cmsCloseProfile(g_in_profile);
        g_in_profile = NULL;
    }
    g_active = 0;
}

const char *color_active_profile(void)
{
    return g_active ? g_profile : "";
}


static double srgb_decode(double v)
{
    if (v <= 0.04045) {
        return v / 12.92;
    }
    return pow((v + 0.055) / 1.055, 2.4);
}

int color_export_default_icc(const char *path)
{
    unsigned char lut[3][256];
    cmsUInt16Number table[3][256];
    cmsToneCurve *curves[3];
    cmsCIExyY white = { 0.3127, 0.3290, 1.0 };
    cmsCIExyYTRIPLE primaries = {
        { 0.6400, 0.3300, 1.0 },
        { 0.3000, 0.6000, 1.0 },
        { 0.1500, 0.0600, 1.0 }
    };
    cmsHPROFILE profile;
    cmsMLU *mlu;
    int ok;

    if (!path || !*path) {
        return -1;
    }

    image_transform_default_lut(lut);
    for (int c = 0; c < 3; ++c) {
        for (int i = 0; i < 256; ++i) {
            double linear = srgb_decode((double)lut[c][i] / 255.0);
            table[c][i] = (cmsUInt16Number)(linear * 65535.0 + 0.5);
        }
        curves[c] = cmsBuildTabulatedToneCurve16(NULL, 256, table[c]);
        if (!curves[c]) {
            LOG_ERROR("cannot build tone curve %d", c);
            while (c-- > 0) {
                cmsFreeToneCurve(curves[c]);
            }
            return -1;
        }
    }

    profile = cmsCreateRGBProfile(&white, &primaries, curves);
    for (int c = 0; c < 3; ++c) {
        cmsFreeToneCurve(curves[c]);
    }
    if (!profile) {
        LOG_ERROR("cannot create default ICC profile");
        return -1;
    }

    mlu = cmsMLUalloc(NULL, 1);
    if (mlu) {
        cmsMLUsetASCII(mlu, "en", "US",
                       "hp5400scan built-in tone curves (sRGB primaries)");
        cmsWriteTag(profile, cmsSigProfileDescriptionTag, mlu);
        cmsMLUfree(mlu);
    }

    ok = cmsSaveProfileToFile(profile, path);
    cmsCloseProfile(profile);
    if (!ok) {
        LOG_ERROR("cannot write ICC profile: %s", path);
        return -1;
    }
    LOG_INFO("ICC written: %s", path);
    return 0;
}

#else /* !HP5400_HAVE_LCMS2 */

int color_available(void)
{
    return 0;
}

int color_begin(const char *icc_path, int intent)
{
    (void)intent;
    if (icc_path && *icc_path) {
        LOG_ERROR("ICC support is not built (lcms2 was not found)");
        return -1;
    }
    return 0;
}

void color_apply_line(unsigned char *rgb, int len)
{
    (void)rgb;
    (void)len;
}

void color_end(void)
{
}

const char *color_active_profile(void)
{
    return "";
}

int color_export_default_icc(const char *path)
{
    (void)path;
    LOG_ERROR("ICC export is not available (build without lcms2)");
    return -1;
}

#endif /* HP5400_HAVE_LCMS2 */

