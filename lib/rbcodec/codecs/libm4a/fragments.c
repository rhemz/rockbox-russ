/* SPDX-License-Identifier: GPL-2.0-or-later */
/*
 * Fragmented MP4: after the moov come fragments, each a moof with the frame
 * tables of the mdat behind it.  The moov's own tables are empty or cover
 * only the start of the file.
 *
 * A moof has a traf for each track in it, and a traf has truns, each a run
 * of frames that follow each other in the file.  Only the run being played
 * is kept, as where it is and how many frames it has.  The next is read when
 * playback gets to it.
 *
 * Boxes tile the box they are in, so one position is enough to go through
 * them: a moof, or a traf of the track played, is entered by going on after
 * its header, and any other box is passed.  The position only ever grows,
 * whatever sizes the file has, so a walk always ends.
 *
 * Frames are numbered on from those of the moov's tables.  After a seek the
 * number is only right in being the first frame or not: counting would mean
 * reading every moof on the way.
 */

#include <string.h>
#include "codeclib.h"
#include "m4a.h"

#define BE32(p) (((uint32_t)(p)[0] << 24) | ((uint32_t)(p)[1] << 16) | \
                 ((uint32_t)(p)[2] << 8) | (uint32_t)(p)[3])

#define NO_FRAME 0xffffffff

/* The most boxes to pass in a row without finding frames to play. */
#define BOXES_MAX 1024

/* Seeking looks for a moof near the target instead of going through all
 * those before it.  It ends this close to the target, */
#define NEAR_SECONDS 10
#define NEAR_BYTES   (128 * 1024)
/* starts this far before where the target should be, */
#define BACK_BYTES   (64 * 1024)
/* and reads at most this much to find one moof. */
#define SCAN_BYTES   (1024 * 1024)
#define SEARCHES_MAX 16

/* trun flags */
#define TRUN_OFFSET      0x001
#define TRUN_FIRST_FLAGS 0x004
#define TRUN_DURATION    0x100
#define TRUN_SIZE        0x200
#define TRUN_FLAGS       0x400
#define TRUN_CTS         0x800

typedef struct
{
    fourcc_t type;
    uint32_t body;                  /* where the contents start */
    uint32_t end;
} box_t;

/* n bytes of the file at pos, good until the next call, or NULL. */
static const unsigned char *peek(stream_t *stream, uint32_t pos, size_t n)
{
    size_t got;
    const unsigned char *p;

    if (pos >= (uint32_t)stream->ci->filesize || !stream->ci->seek_buffer(pos))
        return NULL;
    p = stream->ci->request_buffer(&got, n);
    return p && got >= n ? p : NULL;
}

/* The box at pos, cut off at the end of the file. */
static bool read_box(stream_t *stream, uint32_t pos, box_t *box)
{
    const uint32_t left = stream->ci->filesize - pos;
    const unsigned char *p = peek(stream, pos, 8);
    uint32_t size, header = 8;

    if (!p)
        return false;
    size = BE32(p);
    box->type = BE32(p + 4);
    if (size == 1)                      /* 64-bit size */
    {
        p = peek(stream, pos, 16);
        if (!p)
            return false;
        size = BE32(p + 8) ? 0 : BE32(p + 12);
        header = 16;
    }
    if (size == 0 || size > left)
        size = left;
    if (size < header)
        return false;
    box->body = pos + header;
    box->end = pos + size;
    return true;
}

/* Whether a traf is of the track played: its tfhd, which comes first, has
 * the ID. */
static bool is_our_traf(stream_t *stream, const m4a_fragments_t *f,
                        const box_t *traf)
{
    const unsigned char *p;

    if (traf->end - traf->body < 16)
        return false;
    p = peek(stream, traf->body, 16);
    return p && BE32(p + 4) == MAKEFOURCC('t','f','h','d') &&
           BE32(p + 12) == f->track_id;
}

static void read_tfhd(stream_t *stream, m4a_fragments_t *f, const box_t *box)
{
    const uint32_t filesize = stream->ci->filesize;
    const uint32_t len = box->end - box->body;
    const unsigned char *p;
    uint32_t flags, need = 8;

    p = len >= need ? peek(stream, box->body, need) : NULL;
    if (!p)
        return;
    flags = BE32(p);
    need += (flags & 0x01 ? 8 : 0) + (flags & 0x02 ? 4 : 0) +
            (flags & 0x08 ? 4 : 0) + (flags & 0x10 ? 4 : 0);
    p = len >= need ? peek(stream, box->body, need) : NULL;
    if (!p)
        return;
    p += 8;
    if (flags & 0x01)                   /* base data offset */
    {
        f->base = BE32(p) ? filesize : BE32(p + 4);
        f->data_next = f->base;
        p += 8;
    }
    if (flags & 0x02)                   /* sample description */
        p += 4;
    if (flags & 0x08)
    {
        f->duration = BE32(p);
        p += 4;
    }
    if (flags & 0x10)
        f->size = BE32(p);
}

static bool read_tfdt(stream_t *stream, const box_t *box, uint64_t *time)
{
    const uint32_t len = box->end - box->body;
    const unsigned char *p = len >= 8 ? peek(stream, box->body, 8) : NULL;

    if (!p)
        return false;
    if (p[0] == 0)
    {
        *time = BE32(p + 4);
        return true;
    }
    p = len >= 12 ? peek(stream, box->body, 12) : NULL;
    if (!p)
        return false;
    *time = ((uint64_t)BE32(p + 4) << 32) | BE32(p + 8);
    return true;
}

/* Make a trun the run to play.  Returns false if there is nothing to play
 * in it. */
static bool read_trun(stream_t *stream, m4a_fragments_t *f, const box_t *box)
{
    const uint32_t filesize = stream->ci->filesize;
    const uint32_t len = box->end - box->body;
    const unsigned char *p;
    uint32_t flags, count, most, header, entry = 0, bit;
    int64_t offset = f->data_next;

    p = len >= 8 ? peek(stream, box->body, 8) : NULL;
    if (!p)
        return false;
    flags = BE32(p);
    count = BE32(p + 4);

    header = 8 + (flags & TRUN_OFFSET ? 4 : 0) +
             (flags & TRUN_FIRST_FLAGS ? 4 : 0);
    if (len < header)
        return false;
    if (flags & TRUN_OFFSET)
    {
        p = peek(stream, box->body, 12);
        if (!p)
            return false;
        offset = (int64_t)f->base + (int32_t)BE32(p + 8);
    }
    if (offset <= 0 || offset >= filesize)
        return false;

    for (bit = TRUN_DURATION; bit <= TRUN_CTS; bit <<= 1)
        entry += flags & bit ? 4 : 0;
    if (entry && count > (len - header) / entry)
        count = (len - header) / entry;
    if (!(flags & TRUN_SIZE))
    {
        if (!f->size)
            return false;
        most = (filesize - (uint32_t)offset) / f->size + 1;
        if (count > most)
            count = most;
    }
    if (!count)
        return false;

    f->run_flags = flags;
    f->run_entry = entry;
    f->run_entries = box->body + header;
    f->run_count = count;
    f->run_offset = offset;
    f->run_last_duration = f->duration;
    if (flags & TRUN_DURATION)
    {
        p = peek(stream, f->run_entries + (count - 1) * entry, 4);
        if (p)
            f->run_last_duration = BE32(p);
    }
    f->data_next = 0;
    return true;
}

/* Go on from the boxes just read to the next that matter: another run of
 * this moof, or what comes after its mdat.  Doing it now saves coming back
 * for it when the run has been played, which could cost a refill of the
 * playback buffer. */
static void skip_to_next(stream_t *stream, m4a_fragments_t *f)
{
    box_t box;
    int n;

    for (n = 0; n < 16 && read_box(stream, f->pos, &box); n++)
    {
        if (box.type == MAKEFOURCC('t','r','u','n') ||
            box.type == MAKEFOURCC('m','o','o','f') ||
            (box.type == MAKEFOURCC('t','r','a','f') &&
             is_our_traf(stream, f, &box)))
            break;
        f->pos = box.end;
        if (box.type == MAKEFOURCC('m','d','a','t'))
            break;
    }
}

/* Find the next run of frames, from f->pos on, and make it the one to play.
 * f->time is then the time it starts at, if the file or the caller says. */
static bool next_run(stream_t *stream, m4a_fragments_t *f)
{
    box_t box;
    uint64_t time;
    int n;

    for (n = 0; n < BOXES_MAX && read_box(stream, f->pos, &box); n++)
    {
        const uint32_t start = f->pos;

        f->pos = box.end;
        switch (box.type)
        {
        case MAKEFOURCC('m','o','o','f'):
            f->moof = start;
            f->pos = box.body;
            break;
        case MAKEFOURCC('t','r','a','f'):
            if (is_our_traf(stream, f, &box))
            {
                f->base = f->data_next = f->moof;
                f->duration = f->trex_duration;
                f->size = f->trex_size;
                f->pos = box.body;
            }
            break;
        case MAKEFOURCC('t','f','h','d'):
            read_tfhd(stream, f, &box);
            break;
        case MAKEFOURCC('t','f','d','t'):
            if (f->has_tfdt && read_tfdt(stream, &box, &time) &&
                time - f->time_base < ((uint64_t)1 << 63))
                f->time = time - f->time_base;
            break;
        case MAKEFOURCC('t','r','u','n'):
            if (read_trun(stream, f, &box))
            {
                skip_to_next(stream, f);
                return true;
            }
            break;
        }
        stream->ci->yield();
    }
    f->ended = true;
    return false;
}

/* The time in the tfdt of the track's first traf from pos on: in the moof
 * there, or if any is true in any moof after it too. */
static bool find_tfdt(stream_t *stream, const m4a_fragments_t *f,
                      uint32_t pos, bool any, uint64_t *time)
{
    box_t box;
    int n;

    for (n = 0; n < BOXES_MAX && read_box(stream, pos, &box); n++)
    {
        pos = box.end;
        switch (box.type)
        {
        case MAKEFOURCC('m','o','o','f'):
            pos = box.body;
            break;
        case MAKEFOURCC('t','r','a','f'):
            if (is_our_traf(stream, f, &box))
                pos = box.body;
            break;
        case MAKEFOURCC('t','f','d','t'):
            return read_tfdt(stream, &box, time);
        case MAKEFOURCC('t','r','u','n'):
            return false;
        case MAKEFOURCC('m','d','a','t'):
            if (!any)
                return false;
            break;
        }
    }
    return false;
}

/* The first moof in the file from pos up to end that has the time of the
 * track played.  Nothing says where one is, but its first bytes are always
 * the same.  Returns false, with *more true if that is for having read
 * SCAN_BYTES. */
static bool scan_for_moof(stream_t *stream, const m4a_fragments_t *f,
                          uint32_t pos, uint32_t end, uint32_t *moof,
                          uint64_t *time, bool *more)
{
    static const char sign[12] = "moof\0\0\0\x10mfhd";

    *more = end - pos > SCAN_BYTES;
    if (*more)
        end = pos + SCAN_BYTES;

    while (end - pos > 4 + sizeof(sign))
    {
        size_t i, n = end - pos > 4096 ? 4096 : end - pos;
        const char *p = (const char *)peek(stream, pos, n);

        if (!p)
            return false;
        n -= sizeof(sign);
        for (i = 4; i <= n; i++)
        {
            if (p[i] == 'm' && !memcmp(p + i, sign, sizeof(sign)))
                break;
        }
        if (i <= n)
        {
            *moof = pos + i - 4;
            if (find_tfdt(stream, f, *moof, false, time))
            {
                *time -= f->time_base;
                return true;
            }
            i++;
        }
        pos += i - 4;
        stream->ci->yield();
    }
    return false;
}

/* Set f->pos to a moof not far before time target or file offset loc, the
 * one not wanted being the highest there is, and f->time to its time. */
static void approach(stream_t *stream, m4a_fragments_t *f, uint64_t target,
                     uint32_t loc)
{
    const bool by_time = loc == 0xffffffff;
    uint32_t hi = stream->ci->filesize, back = BACK_BYTES;
    uint64_t hi_time = (uint64_t)stream->ci->id3->length * f->timescale / 1000;
    int n;

    f->pos = f->first;
    f->time = f->table_time;
    if (!f->has_tfdt)
        return;                         /* a moof does not say its time */

    for (n = 0; n < SEARCHES_MAX; n++)
    {
        uint32_t at = loc, moof;
        uint64_t time;
        bool more;

        if (by_time)
        {
            /* where it would be at a constant bitrate */
            const uint64_t span = hi_time - f->time;
            uint64_t ahead = target - f->time;

            if (target <= f->time || hi_time <= f->time ||
                span >= (uint64_t)1 << 48 ||
                ahead < (uint64_t)NEAR_SECONDS * f->timescale)
                return;
            if (ahead > span)
                ahead = span;
            at = f->pos + ((((uint64_t)(hi - f->pos)) *
                            ((ahead << 16) / span)) >> 16);
        }
        else if (loc < f->pos || loc - f->pos < NEAR_BYTES)
        {
            return;
        }

        if (at - f->pos <= back)
            return;
        at -= back;
        if (at >= hi)
            at = hi;
        if (scan_for_moof(stream, f, at, hi, &moof, &time, &more))
        {
            if (time < f->time)
                return;                 /* the times are of no use */
            if (time <= target && moof <= loc)
            {
                f->pos = moof;
                f->time = time;
                back = BACK_BYTES;
                continue;
            }
            hi_time = time;
        }
        else if (more)
        {
            return;                     /* fragments too long to look for */
        }
        /* none before the target from there on: from further back */
        hi = at;
        back *= 2;
    }
}

/* Go through the frames of the run up to the one that ends after time target
 * or file offset loc.  *n frames of *bytes in all come before it, and it
 * starts at f->time.  Returns false if it is not in this run. */
static bool find_in_run(stream_t *stream, m4a_fragments_t *f,
                        uint64_t target, uint32_t loc, uint32_t *n,
                        uint32_t *bytes)
{
    const uint32_t left = stream->ci->filesize - f->run_offset;
    const uint32_t ahead = loc > f->run_offset ? loc - f->run_offset : 0;
    const uint32_t entry = f->run_entry;
    uint32_t duration = f->duration, size = f->size;

    *n = *bytes = 0;

    if (!(f->run_flags & (TRUN_DURATION | TRUN_SIZE)))
    {
        /* all alike */
        uint32_t i = f->run_count;

        if (ahead / size < i)
            i = ahead / size;
        if (target < f->time)
            i = 0;
        else if (duration && (target - f->time) / duration < i)
            i = (target - f->time) / duration;
        *n = i;
        *bytes = i * size;              /* read_trun() has seen it fits */
        f->time += (uint64_t)i * duration;
        return i < f->run_count;
    }

    while (*n < f->run_count)
    {
        uint32_t k = f->run_count - *n;
        const unsigned char *p;

        if (k > 256)
            k = 256;
        p = peek(stream, f->run_entries + *n * entry, k * entry);
        if (!p)
            return false;
        for (; k; k--, p += entry)
        {
            const unsigned char *q = p;

            if (f->run_flags & TRUN_DURATION)
            {
                duration = BE32(q);
                q += 4;
            }
            if (f->run_flags & TRUN_SIZE)
                size = BE32(q);
            if (size > left - *bytes)
                return false;           /* the file ends in this frame */
            if (f->time + duration > target || *bytes + size > ahead)
                return true;
            f->time += duration;
            *bytes += size;
            (*n)++;
        }
    }
    return false;
}

/* How many PCM samples a second m4a_seek() and its callers count in. */
static uint32_t pcm_rate(stream_t *stream)
{
    const struct mp3entry *id3 = stream->ci->id3;

    return id3->needs_upsampling_correction ? id3->frequency / 2
                                            : id3->frequency;
}

/* The fragments from the first again, once the moov's tables are done. */
void m4a_fragments_rewind(demux_res_t *res)
{
    m4a_fragments_t *f = &res->frag;

    f->pos = f->first;
    f->time = f->table_time;
    f->run_end = 0;
    f->run_frame = NO_FRAME;
    f->last_frame = NO_FRAME;
    f->ended = false;
}

/* See what there is after the moov, which ends at pos.  Returns false if
 * that is no fragments. */
bool m4a_fragments_init(demux_res_t *res, stream_t *stream, uint32_t pos)
{
    m4a_fragments_t *f = &res->frag;
    uint64_t time;
    uint32_t i;
    box_t box;
    int n;

    f->present = false;
    if (!f->timescale)
        return false;
    for (n = 0; ; n++)
    {
        if (n == BOXES_MAX || !read_box(stream, pos, &box))
            return false;
        if (box.type == MAKEFOURCC('m','o','o','f'))
            break;
        pos = box.end;
    }
    f->present = true;
    f->first = pos;

    /* how long what the moov's tables have is */
    f->table_time = 0;
    for (i = 0; i < res->num_time_to_samples; i++)
    {
        if (res->time_to_sample)
        {
            f->table_time += (uint64_t)res->time_to_sample[i].sample_count *
                             res->time_to_sample[i].sample_duration;
        }
        else
        {
            const unsigned char *p =
                peek(stream, res->time_to_sample_offset + 8 * i, 8);
            if (!p)
                break;
            f->table_time += (uint64_t)BE32(p) * BE32(p + 4);
        }
    }

    /* a recording of a live stream does not start at time 0 */
    f->has_tfdt = find_tfdt(stream, f, pos, true, &time);
    f->time_base = f->has_tfdt ? time - f->table_time : 0;

    m4a_fragments_rewind(res);
    return true;
}

/* Make the next run start with the given frame.  The one before it, if any,
 * has just been played. */
static bool load_run(demux_res_t *res, stream_t *stream, uint32_t frame)
{
    m4a_fragments_t *f = &res->frag;
    const uint32_t resume_at = stream->ci->curpos;

    f->end_duration = f->run_last_duration;
    if (f->ended)
        return false;
    if (!f->data_next)
        f->data_next = resume_at;       /* on from the run before */
    if (!next_run(stream, f))
    {
        stream->ci->seek_buffer(resume_at);
        return false;
    }
    f->run_frame = frame;
    f->run_end = frame + f->run_count;
    return true;
}

bool m4a_more_frames(demux_res_t *res, stream_t *stream, uint32_t frame)
{
    m4a_fragments_t *f = &res->frag;
    const uint32_t pos = stream->ci->curpos;
    bool stuck;

    if (frame < res->num_sample_byte_sizes)
        return true;
    if (!f->present)
        return false;

    /* A frame that could not be decoded leaves the position where it was:
     * give up the rest of the run, whose frames cannot be found. */
    stuck = frame != f->last_frame && pos == f->last_pos &&
            f->last_frame != NO_FRAME;
    f->last_frame = frame;
    f->last_pos = pos;
    if (frame < f->run_end &&
        (frame == f->run_frame || (!stuck && pos < (uint32_t)stream->ci->filesize)))
        return true;
    return load_run(res, stream, frame);
}

bool m4a_is_last_frame(demux_res_t *res, stream_t *stream, uint32_t frame)
{
    m4a_fragments_t *f = &res->frag;

    if (!f->present)
        return frame == res->num_sample_byte_sizes - 1;
    if (frame + 1 < res->num_sample_byte_sizes ||
        (frame >= res->num_sample_byte_sizes && frame + 1 != f->run_end))
        return false;
    return !load_run(res, stream, frame + 1);
}

uint32_t m4a_last_frame_duration(demux_res_t *res, stream_t *stream,
                                 uint32_t frame, uint32_t frame_samples)
{
    const m4a_fragments_t *f = &res->frag;

    if (!f->present || frame < res->num_sample_byte_sizes)
        return M4A_TABLE_LAST_DURATION(res, frame_samples);
    if (!f->end_duration)
        return frame_samples;
    return ((uint64_t)f->end_duration * stream->ci->id3->frequency +
            f->timescale - 1) / f->timescale;
}

/* Go to the frame at time target or file offset loc: see approach(). */
static unsigned int seek_to(demux_res_t *res, stream_t *stream,
                            uint64_t target, uint32_t loc,
                            uint64_t *sound_samples_done,
                            uint32_t *current_sample)
{
    m4a_fragments_t *f = &res->frag;
    uint32_t frame = res->num_sample_byte_sizes;
    uint32_t n = 0, bytes = 0;
    bool found = false;

    m4a_fragments_rewind(res);
    approach(stream, f, target, loc);
    while (!found && next_run(stream, f))
    {
        found = find_in_run(stream, f, target, loc, &n, &bytes);
        if (!found)
            f->data_next = f->run_offset + bytes;
    }

    if (f->time > f->table_time)
        frame++;                        /* not the first */
    if (found)
    {
        if (!stream->ci->seek_buffer(f->run_offset + bytes))
            return 0;
        f->run_end = frame + f->run_count - n;
    }
    *current_sample = frame;
    *sound_samples_done = f->time * pcm_rate(stream) / f->timescale;
    return 1;
}

/* m4a_seek() for a time in the fragments.  Returns false if it is not. */
bool m4a_fragments_seek(demux_res_t *res, stream_t *stream,
                        uint64_t sound_sample_loc,
                        uint64_t *sound_samples_done,
                        uint32_t *current_sample, uint32_t *ret)
{
    m4a_fragments_t *f = &res->frag;
    uint64_t target;

    if (!f->present)
        return false;
    target = sound_sample_loc * f->timescale / pcm_rate(stream);
    if (target < f->table_time && res->num_sample_byte_sizes)
    {
        m4a_fragments_rewind(res);
        return false;
    }
    *ret = seek_to(res, stream, target, 0xffffffff, sound_samples_done,
                   current_sample);
    return true;
}

/* m4a_seek_raw(), the same. */
bool m4a_fragments_seek_raw(demux_res_t *res, stream_t *stream,
                            uint32_t file_loc, uint64_t *sound_samples_done,
                            uint32_t *current_sample, uint32_t *ret)
{
    m4a_fragments_t *f = &res->frag;

    if (!f->present)
        return false;
    if (file_loc < f->first && res->num_sample_byte_sizes)
    {
        m4a_fragments_rewind(res);
        return false;
    }
    if (file_loc == 0xffffffff)
        file_loc--;
    *ret = seek_to(res, stream, ~(uint64_t)0, file_loc, sound_samples_done,
                   current_sample);
    return true;
}
