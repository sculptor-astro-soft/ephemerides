/* Ephemerides — .starplan (ver starplan.h). Un lector y un escritor de ZIP mínimos con zlib: el lector usa el
 * directorio central, porque Android (ZipOutputStream) escribe los tamaños después de los datos.
 * Copyright (C) 2026 Sculptor Astro Soft. GPL v3 o posterior. */
#include "starplan.h"
#include "json.h"
#include "gettext.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <zlib.h>

#define MAX_ZIP (4 << 20)

static unsigned u16(const unsigned char *p) { return p[0] | p[1] << 8; }
static unsigned long u32(const unsigned char *p)
{
    return (unsigned long)p[0] | (unsigned long)p[1] << 8 | (unsigned long)p[2] << 16 | (unsigned long)p[3] << 24;
}

/* Una entrada del ZIP, descomprimida (terminada en 0). NULL si no está o no se pudo. */
static char *zip_entry(const unsigned char *z, size_t n, const char *name, size_t *len)
{
    /* el final del directorio central: la firma 06054b50 en los últimos 64 KB */
    long eocd = -1;
    for (long i = (long)n - 22; i >= 0 && i >= (long)n - 22 - 65535; i--)
        if (u32(z + i) == 0x06054b50UL) { eocd = i; break; }
    if (eocd < 0) return NULL;
    unsigned entries = u16(z + eocd + 10);
    unsigned long cd = u32(z + eocd + 16);
    for (unsigned k = 0; k < entries && cd + 46 <= n; k++) {
        const unsigned char *c = z + cd;
        if (u32(c) != 0x02014b50UL) return NULL;
        unsigned method = u16(c + 10), nlen = u16(c + 28), xlen = u16(c + 30), clen = u16(c + 32);
        unsigned long crc = u32(c + 16), csize = u32(c + 20), usize = u32(c + 24), off = u32(c + 42);
        if (cd + 46 + nlen > n) return NULL;
        if (nlen == strlen(name) && !memcmp(c + 46, name, nlen)) {
            if (off + 30 > n || u32(z + off) != 0x04034b50UL || usize > MAX_ZIP) return NULL;
            size_t data = off + 30 + u16(z + off + 26) + u16(z + off + 28);
            if (data + csize > n) return NULL;
            char *out = malloc(usize + 1);
            if (!out) return NULL;
            if (method == 0 && csize == usize) memcpy(out, z + data, usize);
            else if (method == 8) {
                z_stream s;
                memset(&s, 0, sizeof s);
                if (inflateInit2(&s, -MAX_WBITS) != Z_OK) { free(out); return NULL; }
                s.next_in = (Bytef *)(z + data);
                s.avail_in = (uInt)csize;
                s.next_out = (Bytef *)out;
                s.avail_out = (uInt)usize;
                int r = inflate(&s, Z_FINISH);
                inflateEnd(&s);
                if (r != Z_STREAM_END || s.total_out != usize) { free(out); return NULL; }
            } else { free(out); return NULL; }
            if (crc32(0L, (const Bytef *)out, (uInt)usize) != crc) { free(out); return NULL; }
            out[usize] = 0;
            *len = usize;
            return out;
        }
        cd += 46 + nlen + xlen + clen;
    }
    return NULL;
}

int starplan_read(const char *path, EpPlan *p, char *err, int errlen)
{
    FILE *f = fopen(path, "rb");
    if (!f) { snprintf(err, (size_t)errlen, _("no se pudo abrir: %s"), path); return 0; }
    unsigned char *z = malloc(MAX_ZIP);
    size_t n = z ? fread(z, 1, MAX_ZIP, f) : 0;
    fclose(f);
    size_t len;
    char *man = z ? zip_entry(z, n, "manifest.json", &len) : NULL;
    char *js = z ? zip_entry(z, n, "plan.json", &len) : NULL;
    free(z);
    int ok = 0;
    if (man && js) {
        JVal *m = json_parse(man), *j = json_parse(js);
        if (m && !strcmp(json_str(json_get(m, "format"), ""), "starplan") && j && plan_from_json(j, p)) ok = 1;
        json_free(m);
        json_free(j);
    }
    free(man);
    free(js);
    if (!ok) snprintf(err, (size_t)errlen, _("%s no es un .starplan válido"), path);
    return ok;
}

/* ------------------------------------------------------------------ escribir */
static void p16(FILE *f, unsigned v) { fputc(v & 255, f); fputc(v >> 8 & 255, f); }
static void p32(FILE *f, unsigned long v) { p16(f, v & 0xffff); p16(f, v >> 16 & 0xffff); }

typedef struct { const char *name; unsigned long crc, csize, usize, off; } Entry;

static int put_entry(FILE *f, Entry *e, const char *data, size_t len, unsigned dtime, unsigned ddate)
{
    uLongf cap = compressBound((uLong)len) + 16;
    unsigned char *buf = malloc(cap);
    if (!buf) return 0;
    z_stream s;
    memset(&s, 0, sizeof s);
    if (deflateInit2(&s, Z_BEST_COMPRESSION, Z_DEFLATED, -MAX_WBITS, 8, Z_DEFAULT_STRATEGY) != Z_OK) { free(buf); return 0; }
    s.next_in = (Bytef *)data;
    s.avail_in = (uInt)len;
    s.next_out = buf;
    s.avail_out = (uInt)cap;
    int r = deflate(&s, Z_FINISH);
    unsigned long csize = s.total_out;
    deflateEnd(&s);
    if (r != Z_STREAM_END) { free(buf); return 0; }
    e->crc = crc32(0L, (const Bytef *)data, (uInt)len);
    e->csize = csize;
    e->usize = (unsigned long)len;
    e->off = (unsigned long)ftell(f);
    p32(f, 0x04034b50UL); p16(f, 20); p16(f, 0x0800); p16(f, 8); p16(f, dtime); p16(f, ddate);
    p32(f, e->crc); p32(f, e->csize); p32(f, e->usize); p16(f, (unsigned)strlen(e->name)); p16(f, 0);
    fputs(e->name, f);
    fwrite(buf, 1, csize, f);
    free(buf);
    return 1;
}

int starplan_write(const EpPlan *p, const char *path, char *err, int errlen)
{
    /* plan.json en memoria */
    char *js = NULL;
    size_t jlen = 0;
    FILE *m = open_memstream(&js, &jlen);
    if (!m || !plan_write_json(p, m)) { if (m) fclose(m); free(js); snprintf(err, (size_t)errlen, "memoria"); return 0; }
    fclose(m);
    const char *man = "{\"format\": \"starplan\", \"version\": 1, \"app\": \"Ephemerides · Sculptor Astro Soft\"}\n";
    time_t t = time(NULL);
    struct tm lt;
    localtime_r(&t, &lt);
    unsigned dtime = (unsigned)(lt.tm_hour << 11 | lt.tm_min << 5 | lt.tm_sec / 2);
    unsigned ddate = (unsigned)((lt.tm_year - 80) << 9 | (lt.tm_mon + 1) << 5 | lt.tm_mday);
    char tmp[1200];
    snprintf(tmp, sizeof tmp, "%s.tmp", path);
    FILE *f = fopen(tmp, "wb");
    if (!f) { free(js); snprintf(err, (size_t)errlen, _("no se pudo escribir %s"), path); return 0; }
    Entry e[2] = { { "manifest.json", 0, 0, 0, 0 }, { "plan.json", 0, 0, 0, 0 } };
    int ok = put_entry(f, &e[0], man, strlen(man), dtime, ddate) && put_entry(f, &e[1], js, jlen, dtime, ddate);
    free(js);
    unsigned long cd = (unsigned long)ftell(f);
    for (int i = 0; i < 2 && ok; i++) {
        p32(f, 0x02014b50UL); p16(f, 20); p16(f, 20); p16(f, 0x0800); p16(f, 8); p16(f, dtime); p16(f, ddate);
        p32(f, e[i].crc); p32(f, e[i].csize); p32(f, e[i].usize); p16(f, (unsigned)strlen(e[i].name));
        p16(f, 0); p16(f, 0); p16(f, 0); p16(f, 0); p32(f, 0); p32(f, e[i].off);
        fputs(e[i].name, f);
    }
    unsigned long cdlen = (unsigned long)ftell(f) - cd;
    p32(f, 0x06054b50UL); p16(f, 0); p16(f, 0); p16(f, 2); p16(f, 2); p32(f, cdlen); p32(f, cd); p16(f, 0);
    if (ferror(f)) ok = 0;
    if (fclose(f)) ok = 0;
    if (!ok || rename(tmp, path)) {
        remove(tmp);
        snprintf(err, (size_t)errlen, _("no se pudo escribir %s"), path);
        return 0;
    }
    return 1;
}
