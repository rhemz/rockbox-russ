/***************************************************************************
 *             __________               __   ___.
 *   Open      \______   \ ____   ____ |  | _\_ |__   _______  ___
 *   Source     |       _//  _ \_/ ___\|  |/ /| __ \ /  _ \  \/  /
 *   Jukebox    |    |   (  <_> )  \___|    < | \_\ (  <_> > <  <
 *   Firmware   |____|_  /\____/ \___  >__|_ \|___  /\____/__/\_ \
 *                     \/            \/     \/    \/            \/
 *
 * Copyright (C) 2005 Dave Chapman
 *
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public License
 * as published by the Free Software Foundation; either version 2
 * of the License, or (at your option) any later version.
 *
 * This software is distributed on an "AS IS" basis, WITHOUT WARRANTY OF ANY
 * KIND, either express or implied.
 *
 ****************************************************************************/

#ifndef _M4A_H
#define _M4A_H

#include <codecs.h>
#include <inttypes.h>

/* AAC codecdata appears to always be less than 8 bytes - see
   AudioSpecificConfig2 in libfaad/mp4.c

   ALAC codecdata appears to always be 44 bytes (see alac_set_info in
   libalac/alac.c) but my test file contains 56 bytes.

   So we go safe and round up to 64 bytes - if we find more than this,
   we give an error (even though we could possibly continue), so we
   can increase this buffer.
*/

#define MAX_CODECDATA_SIZE  64

typedef struct {
  struct codec_api* ci;
  int eof;
} stream_t;

typedef uint32_t fourcc_t;

typedef struct
{
    uint32_t first_chunk;
    uint32_t num_samples;
} sample_to_chunk_t;

typedef struct
{
    uint32_t sample_count;
    uint32_t sample_duration;
} time_to_sample_t;

typedef struct
{
    uint32_t sample;
    uint32_t offset;
} sample_offset_t;

/* A place in the chunk tables to go on reading them from. */
typedef struct
{
    uint32_t chunk;                 /* the next chunk, numbered from 1 */
    uint32_t frame;                 /* and its first frame */
    uint32_t stsc_i, next_first, per_chunk;
} chunk_place_t;

#ifdef HAVE_MP4_FRAGMENTS
/* The frames in the fragments that follow the moov: see fragments.c.  Times
 * are in the track's timescale, from the start of the track. */
typedef struct
{
    bool present;
    bool has_tfdt;              /* each fragment says when it starts */
    bool ended;                 /* no more runs from pos on */

    /* from the moov */
    uint32_t track_id;
    uint32_t timescale;
    uint32_t trex_duration, trex_size;  /* of a frame, if nothing else says */

    uint32_t first;             /* the first moof */
    uint64_t table_time;        /* how long the moov's own frames play */
    uint64_t time_base;         /* what a tfdt counts from */

    uint32_t pos;               /* the next box to read */
    uint32_t moof;              /* the moof and traf it is in, if any: */
    uint32_t base;              /*   what data offsets are from */
    uint32_t data_next;         /*   the next run's data, 0 if after the last */
    uint32_t duration, size;    /*   of each frame, unless the run says */
    uint64_t time;              /*   when the next frame starts, in a seek */

    /* the run being played */
    uint32_t run_flags;
    uint32_t run_entries;       /* where its table is, */
    uint32_t run_entry;         /* with this many bytes a frame */
    uint32_t run_count;
    uint32_t run_offset;        /* where its data is */
    uint32_t run_last_duration;
    uint32_t run_frame;         /* its first frame: go to run_offset for it */
    uint32_t run_end;           /* the frame after its last */
    uint32_t end_duration;      /* of the last frame of the run before */

    uint32_t last_frame, last_pos;  /* m4a_more_frames() was last asked for */
} m4a_fragments_t;
#endif

typedef struct
{
    uint16_t num_channels;
    uint16_t sound_sample_size;
    uint32_t sound_sample_rate;
    fourcc_t format;
    void *buf;

    int32_t sample_to_chunk_offset;
    uint32_t num_sample_to_chunks;

    /* The seek index: seek_offsets[i] is the file offset of frame
     * i * seek_step.  See demux.c. */
    uint32_t *seek_offsets;
    uint32_t num_seek_offsets;
    uint32_t seek_step;

    /* The first frame, and its file offset, of each chunk that does not
     * follow straight on from the chunk before it, the first chunk
     * included.  For a file too long to have seek_offsets[] it is every
     * lookup_step'th chunk instead, and is what there is to seek with. */
    sample_offset_t *lookup_table;
    uint32_t num_lookup_table;
    uint32_t lookup_step;

    /* If there was not room for all of them, lookup_table[] has those for
     * frames lookup_first up to lookup_end, with room for lookup_room, and
     * is filled again from the file when playback leaves them, or a seek
     * in an index of chunks does: see m4a_lookup_refill().  lookup_next is
     * where they stopped. */
    uint32_t lookup_first;
    uint32_t lookup_end;
    uint32_t lookup_room;
    chunk_place_t lookup_next;
#ifdef HAVE_MP4_LONG_FILES
    /* Chunks do not all follow straight on from the one before.  Without
     * gaps playback does not need the table. */
    bool lookup_gaps;
#endif
    stream_t *stream;

    time_to_sample_t *time_to_sample;
    uint32_t num_time_to_samples;
    uint32_t time_to_sample_offset;

    /* The frame sizes and chunk offsets stay in the file; they are read
     * once, to make the seek index. */
    uint32_t num_sample_byte_sizes;
    int32_t sample_byte_sizes_offset;
    uint32_t num_chunks;
    int32_t chunk_offset_offset;
    bool chunk_offsets_wide;    /* co64: 8 bytes each, not 4 */

    uint32_t codecdata_len;
    uint8_t codecdata[MAX_CODECDATA_SIZE];

    int mdat_offset;
    uint32_t mdat_len;
#ifdef HAVE_MP4_FRAGMENTS
    m4a_fragments_t frag;
#endif
#if 0
    void *mdat;
#endif
} demux_res_t;

int qtmovie_read(stream_t *stream, demux_res_t *demux_res);

#ifndef MAKEFOURCC
#define MAKEFOURCC(ch0, ch1, ch2, ch3) ( \
    ( (int32_t)(char)(ch0) << 24 ) | \
    ( (int32_t)(char)(ch1) << 16 ) | \
    ( (int32_t)(char)(ch2) << 8 ) | \
    ( (int32_t)(char)(ch3) ) )
#endif

#ifndef SLPITFOURCC
/* splits it into ch0, ch1, ch2, ch3 - use for printf's */
#define SPLITFOURCC(code) \
    (char)((int32_t)code >> 24), \
    (char)((int32_t)code >> 16), \
    (char)((int32_t)code >> 8), \
    (char)code
#endif

void stream_read(stream_t *stream, size_t len, void *buf);

int32_t stream_tell(stream_t *stream);
int32_t stream_read_int32(stream_t *stream);
uint32_t stream_read_uint32(stream_t *stream);

uint16_t stream_read_uint16(stream_t *stream);

uint8_t stream_read_uint8(stream_t *stream);

void stream_skip(stream_t *stream, size_t skip);
void stream_seek(stream_t *stream, size_t offset);

int stream_eof(stream_t *stream);

void stream_create(stream_t *stream,struct codec_api* ci);
unsigned int get_sample_offset(demux_res_t *demux_res, uint32_t sample);
unsigned int m4a_seek (demux_res_t* demux_res, stream_t* stream,
    uint64_t sound_sample_loc, uint64_t* sound_samples_done,
    uint32_t* current_sample, uint32_t* lookup_table_idx);
unsigned int m4a_seek_raw (demux_res_t* demux_res, stream_t* stream,
    uint32_t file_loc, uint64_t* sound_samples_done, uint32_t* current_sample, uint32_t* lookup_table_idx);
int m4a_check_sample_offset(demux_res_t *demux_res, uint32_t frame, uint32_t *start);
void m4a_lookup_refill(demux_res_t *demux_res, stream_t *stream,
                       uint32_t frame);
#ifdef HAVE_MP4_LONG_FILES
bool m4a_lookup_fill(demux_res_t *res, stream_t *stream, uint32_t frame);
uint32_t m4a_chunk_frame(demux_res_t *res, stream_t *stream,
                         uint32_t file_loc);
#endif

/* The duration of the last frame in the tables: frame_samples if the table
 * of them did not fit in memory. */
#define M4A_TABLE_LAST_DURATION(res, frame_samples) \
    (((res)->num_time_to_samples > 0 && (res)->time_to_sample) ? \
     (res)->time_to_sample[(res)->num_time_to_samples - 1].sample_duration : \
     (frame_samples))

/* m4a_more_frames(): whether there is a frame with this number to play, to
 * be asked once for each frame, in turn.
 * m4a_is_last_frame(): whether the frame just played, with the stream at the
 * end of it, was the last.
 * m4a_last_frame_duration(): and if so, how many PCM samples it is of. */
#ifdef HAVE_MP4_FRAGMENTS
bool m4a_more_frames(demux_res_t *res, stream_t *stream, uint32_t frame);
bool m4a_is_last_frame(demux_res_t *res, stream_t *stream, uint32_t frame);
uint32_t m4a_last_frame_duration(demux_res_t *res, stream_t *stream,
                                 uint32_t frame, uint32_t frame_samples);

bool m4a_fragments_init(demux_res_t *res, stream_t *stream, uint32_t pos);
void m4a_fragments_rewind(demux_res_t *res);
bool m4a_fragments_seek(demux_res_t *res, stream_t *stream,
                        uint64_t sound_sample_loc,
                        uint64_t *sound_samples_done,
                        uint32_t *current_sample, uint32_t *ret);
bool m4a_fragments_seek_raw(demux_res_t *res, stream_t *stream,
                            uint32_t file_loc, uint64_t *sound_samples_done,
                            uint32_t *current_sample, uint32_t *ret);
#else
#define m4a_more_frames(res, stream, frame) \
    ((frame) < (res)->num_sample_byte_sizes)
#define m4a_is_last_frame(res, stream, frame) \
    ((frame) == (res)->num_sample_byte_sizes - 1)
#define m4a_last_frame_duration(res, stream, frame, frame_samples) \
    M4A_TABLE_LAST_DURATION(res, frame_samples)
#endif

#endif /* STREAM_H */
