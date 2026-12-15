#pragma once
#ifdef __cplusplus
extern "C" {
#endif
int progress_start(const char *title);   /* 0 on success; screen is optional */
void progress_set_title(const char *t);
void progress_set(const char *stage, double frac);
/* Stage spans [lo,hi] of the bar; it creeps by elapsed/expected time, capped at 95%. */
void progress_stage(const char *label, double lo, double hi, double expected_secs);
void progress_note(const char *note);  /* small line under the stage, while running */
void progress_detail(const char *d);
void progress_list(const char *lines); /* newline-separated rows shown under the detail (e.g. missing ROMs); NULL clears */
void progress_finish(int ok, const char *msg);
void progress_message_only(int on);   /* hide bar, percentage and time */
void progress_set_total(double secs); /* expected whole-build seconds */
int progress_wait_x(int timeout_secs); /* 1 when X was pressed; 0 on timeout (<=0: wait forever) */
#ifdef __cplusplus
}
#endif
