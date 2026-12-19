#ifndef SSRUN_H
#define SSRUN_H

struct ss_run_state {
    unsigned int armed;
    unsigned int authorized_psp;
    unsigned int doskey_seg;
    unsigned int command_seg;
    unsigned int window;
    unsigned int depth;
    unsigned int busy;
    unsigned int latched;
    unsigned int filter;
    unsigned int disabled;
    unsigned int last_error;
    unsigned int launches;
    unsigned int indos_seg;
    unsigned int indos_off;
    unsigned int mcb_first;
    unsigned int old_ss;
    unsigned int old_sp;
    unsigned int guard_seg;
    unsigned int exec_error;
    unsigned int child_status;
    unsigned int screen_cursor;
    unsigned int screen_shape;
    char path[128];
    unsigned char tail[2];
    unsigned int exec_block[7];
    unsigned int psp;
    unsigned int screen_seg;
    unsigned int reown_mcb;
    unsigned int reown_owner;
    unsigned int reown_size;
    unsigned int stage;
    unsigned int step;
    unsigned int guard_size;
    unsigned int guard_free;
#if SS_DIAG
    unsigned int probe;
    unsigned int walk_max;
    unsigned int walk_seg;
    unsigned int walk_count;
    unsigned int last_seg;
    unsigned int last_owner;
    unsigned int last_size;
    unsigned int next_sig;
    unsigned int chain[72];
#endif
};

extern struct ss_run_state ss_run_state;
extern char ss_notice[];

int ss_prepare(const char *path, unsigned int authorized_psp,
               unsigned int doskey_seg);
int ss_command_enter(unsigned int caller_seg, unsigned int caller_off,
                     unsigned int data_seg, unsigned int data_off);
void ss_command_exit(void);
int ss_dispatch(unsigned int caller_seg, unsigned int caller_off,
                unsigned int data_seg);

#endif
