/* Moon EUR1.0 cosmetic scene node, never a gameplay actor. */
#include "recomp.h"
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
typedef struct {
  uint32_t active;
  float x, y, z, yaw;
  uint32_t model, outfit_valid;
  uint8_t outfit[40];
  uint32_t joint_count;
  float joints[96][10];
} Pose;
_Static_assert(sizeof(Pose) == 3912, "Presence snapshot ABI");
static Pose local, remote;
static double host_seconds, observed_seconds = -100;
static uint32_t ghost, source_node;
static unsigned creations, busy;
static struct {
  uint32_t node, allocator, resource, external, factory;
} resources[2048];
static unsigned resource_next;
static uint32_t ghost_parts[16];
static uint32_t source_parts[16];
static unsigned ghost_part_count, source_part_count;
static uint32_t owned_model, appearance_block;
static unsigned appearance_state;
static uint8_t loading_outfit[40];
static uint32_t loading_model;
static int enabled(void) {
  const char *v = getenv("NEBBY_PRESENCE_ENABLED");
  return v && !strcmp(v, "1");
}
static int read_span(uint8_t *const *pages, uint32_t a, void *out, unsigned n) {
  if (!pages || !n || a > UINT32_MAX - (n - 1))
    return 0;
  for (unsigned i = 0; i < n; ++i) {
    const uint8_t *p = pages[(a + i) >> 12];
    if (!p)
      return 0;
    ((uint8_t *)out)[i] = p[(a + i) & 4095];
  }
  return 1;
}
static int write_span(uint8_t *const *pages, uint32_t a, const void *in,
                      unsigned n) {
  if (!pages || !n || a > UINT32_MAX - (n - 1))
    return 0;
  for (unsigned i = 0; i < n; ++i)
    if (!pages[(a + i) >> 12])
      return 0;
  for (unsigned i = 0; i < n; ++i)
    pages[(a + i) >> 12][(a + i) & 4095] = ((const uint8_t *)in)[i];
  return 1;
}
static int word(Context *c, uint32_t a, uint32_t *out) {
  return read_span(c->read_pages, a, out, 4);
}
static void snapshot_joints(Context *c, uint32_t node, Pose *p) {
  uint32_t count = 0, bones = 0;
  if (!word(c, node + 0xd0, &count) || !count || count > 96 ||
      !word(c, node + 0x100, &bones) || !bones)
    return;
  for (unsigned i = 0; i < count; ++i)
    if (!read_span(c->read_pages, bones + i * 0x10c + 0x20, p->joints[i], 40))
      return;
  p->joint_count = count;
}
static void apply_joints(Context *c, uint32_t node, const Pose *p) {
  uint32_t count = 0, bones = 0;
  if (!p->active || !p->joint_count || !word(c, node + 0xd0, &count) ||
      count != p->joint_count || !word(c, node + 0x100, &bones) || !bones)
    return;
  for (unsigned i = 0; i < count; ++i) {
    uint32_t at = bones + i * 0x10c, dirty = 0;
    if (!word(c, at + 0x78, &dirty))
      return;
    dirty |= 1;
    (void)write_span(c->write_pages, at + 0x20, p->joints[i], 40);
    (void)write_span(c->write_pages, at + 0x78, &dirty, 4);
  }
}
static void pose_node(uint8_t *const *reads, uint8_t *const *writes,
                      uint32_t node, Pose p) {
  if (!node || node > UINT32_MAX - 0x7c)
    return;
  float xyz[] = {p.x, p.active ? p.y : -1000000.f, p.z};
  uint32_t dirty;
  if (!read_span(reads, node + 0x78, &dirty, 4))
    return;
  dirty |= 1;
  if (!write_span(writes, node + 0x20, xyz, sizeof(xyz)))
    return;
  float q[] = {0, sinf(p.yaw * .5f), 0, cosf(p.yaw * .5f)};
  (void)write_span(writes, node + 0x38, q, sizeof(q));
  (void)write_span(writes, node + 0x78, &dirty, 4);
}
void moon_presence_frame(uint8_t *const *reads, uint8_t *const *writes,
                         double seconds, Pose *out, const Pose *peer) {
  host_seconds = seconds;
  remote = *peer;
  *out = local;
  if (seconds - observed_seconds > .2)
    out->active = 0;
  if (!out->active)
    remote.active = 0;
  pose_node(reads, writes, ghost, remote);
}
extern void __real_f_00328640(Context *);
extern void __real_f_003286C0(Context *);
extern void __real_f_00328720(Context *);
static void remember(uint32_t node, uint32_t allocator, uint32_t resource,
                     uint32_t external, uint32_t factory) {
  if (!node || !allocator || !resource)
    return;
  unsigned slot = resource_next++ % 2048;
  resources[slot].node = node;
  resources[slot].allocator = allocator;
  resources[slot].resource = resource;
  resources[slot].external = external;
  resources[slot].factory = factory;
}
typedef struct {
  uint32_t manager, fs, heap;
  uint8_t table[120], param[40];
  int initialized, valid;
} DressResources;
typedef struct {
  uint32_t object, factory, allocator, heap, manager, model;
} DressInstance;
static DressResources dress_resources[32];
static DressInstance dress_instances[64];
static unsigned dress_next;
static DressResources *dress_record(uint32_t manager) {
  for (unsigned i = 0; i < 32; ++i)
    if (dress_resources[i].manager == manager)
      return &dress_resources[i];
  for (unsigned i = 0; i < 32; ++i)
    if (!dress_resources[i].manager) {
      dress_resources[i].manager = manager;
      return &dress_resources[i];
    }
  return NULL;
}
extern void __real_f_004142C0(Context *);
void __wrap_f_004142C0(Context *c) {
  if (enabled() && !busy && !c->thumb && c->r[15] == 0x004142C0u) {
    DressResources *r = dress_record(c->r[0]);
    if (r) {
      r->fs = c->r[1];
      r->heap = c->r[2];
      r->initialized = read_span(c->read_pages, c->r[3], r->table, 120);
    }
  }
  __real_f_004142C0(c);
}
#define DRESS_PARAM(symbol, address, arg)                                      \
  void __wrap_##symbol(Context *c) {                                           \
    if (enabled() && !busy && !c->thumb && c->r[15] == address) {              \
      DressResources *r = dress_record(c->r[0]);                               \
      if (r)                                                                   \
        r->valid = read_span(c->read_pages, c->r[arg], r->param, 40);          \
    }                                                                          \
    __real_##symbol(c);                                                        \
  }
extern void __real_f_0041460C(Context *);
extern void __real_f_00414724(Context *);
extern void __real_f_00415C2C(Context *);
DRESS_PARAM(f_0041460C, 0x0041460Cu, 1)
DRESS_PARAM(f_00414724, 0x00414724u, 2)
DRESS_PARAM(f_00415C2C, 0x00415C2Cu, 2)
extern void __real_f_00411868(Context *);
void __wrap_f_00411868(Context *c) {
  if (enabled() && !busy && !c->thumb && c->r[15] == 0x00411868u) {
    uint32_t manager = 0, model = 0;
    if (word(c, c->r[13], &manager) && word(c, c->r[13] + 4, &model))
      dress_instances[dress_next++ % 64] =
          (DressInstance){c->r[3], c->r[0], c->r[1], c->r[2], manager, model};
  }
  __real_f_00411868(c);
}
static DressInstance *find_dress(uint32_t object) {
  for (unsigned i = 0; i < 64; ++i)
    if (dress_instances[i].object == object)
      return &dress_instances[i];
  return NULL;
}
static void snapshot_appearance(Context *c, uint32_t object, Pose *p) {
  (void)c;
  DressInstance *i = find_dress(object);
  if (!i)
    return;
  DressResources *r = dress_record(i->manager);
  if (!r || !r->valid)
    return;
  p->model = i->model;
  p->outfit_valid = 1;
  memcpy(p->outfit, r->param, 40);
  static unsigned reported;
  if (!reported++)
    fprintf(stderr,
            "PRESENCE_APPEARANCE object=%08x manager=%08x model=%u init=%d "
            "joints=%u\n",
            object, i->manager, i->model, r->initialized, p->joint_count);
}
/* Observe only completed factory calls; original code owns allocations. */
#define OBSERVE(symbol, entry)                                                 \
  void __wrap_##symbol(Context *c) {                                           \
    static struct {                                                            \
      uint32_t tls, allocator, resource, external, lr;                         \
    } pending[16];                                                             \
    unsigned slot = (c->tls >> 9) % 16;                                        \
    if (enabled() && !busy && !c->thumb && c->r[15] == entry) {                \
      pending[slot].tls = c->tls;                                              \
      pending[slot].allocator = c->r[0];                                       \
      pending[slot].resource = c->r[1];                                        \
      pending[slot].external = c->r[2];                                        \
      pending[slot].lr = c->r[14];                                             \
    }                                                                          \
    __real_##symbol(c);                                                        \
    if (enabled() && !busy && !c->exit && pending[slot].tls == c->tls &&       \
        pending[slot].lr && c->r[15] == pending[slot].lr) {                    \
      remember(c->r[0], pending[slot].allocator, pending[slot].resource,       \
               pending[slot].external, entry);                                 \
      pending[slot].lr = 0;                                                    \
    }                                                                          \
  }
OBSERVE(f_00328640, 0x00328640u)
OBSERVE(f_003286C0, 0x003286C0u)
OBSERVE(f_00328720, 0x00328720u)
/* Appearance RPCs may yield to the normal guest SVC/scheduler path. */
static unsigned task_allowed, task_active, task_complete;
static Context task_original;
static uint32_t task_vfp[32], task_fpscr, task_stack, task_address,
    task_args[6], task_result;
static uint8_t task_backup[32768];
static void copy_cpu(Context *to, const Context *from) {
  memcpy(to->r, from->r, sizeof(to->r));
  to->n = from->n;
  to->z = from->z;
  to->c = from->c;
  to->v = from->v;
  to->q = from->q;
  to->thumb = from->thumb;
  to->ge = from->ge;
  to->exclusive = from->exclusive;
  to->exclusive_address = from->exclusive_address;
  to->exit = from->exit;
  to->svc = from->svc;
  to->depth = 0;
}
void moon_presence_resume(Context *c) {
  if (!task_active || c->tls != task_original.tls || c->r[15] != 0x0040D2F8u)
    return;
  task_result = c->r[0];
  (void)write_span(c->write_pages, task_stack, task_backup,
                   sizeof(task_backup));
  copy_cpu(c, &task_original);
  c->exit = 0;
  memcpy(c->vfp, task_vfp, sizeof(task_vfp));
  *c->fpscr = task_fpscr;
  task_active = 0;
  task_complete = 1;
}
/* Retail calls execute on the cooperative game thread, with a private stack
 * slice and preserved host context. No socket operations run in these hooks. */
static int invoke_args(Context *c, Code fn, uint32_t address,
                       const uint32_t args[6], uint32_t *out) {
  if (task_allowed && task_complete) {
    if (task_address != address || memcmp(task_args, args, sizeof(task_args))) {
      fprintf(stderr, "PRESENCE_TASK_RESUME_MISMATCH\n");
      return 0;
    }
    task_complete = 0;
    if (out)
      *out = task_result;
    return 1;
  }
  if (busy || c->r[13] < 32768 || !c->vfp || !c->fpscr)
    return 0;
  uint32_t stack = task_allowed&&appearance_block?appearance_block+0x1800:c->r[13]-32768;
  uint8_t backup[32768];
  if (!read_span(c->read_pages, stack, backup, sizeof(backup)))
    return 0;
  for (unsigned i = 0; i < 32768; ++i)
    if (!c->write_pages[(stack + i) >> 12])
      return 0;
  uint32_t vfp[32], fpscr = *c->fpscr;
  memcpy(vfp, c->vfp, sizeof(vfp));
  Context call = *c;
  call.vfp = vfp;
  call.fpscr = &fpscr;
  for (unsigned i = 0; i < 4; ++i)
    call.r[i] = args[i];
  call.r[13] = stack + 31744;
  if (!write_span(c->write_pages, call.r[13], &args[4], 8))
    return 0;
  call.r[14] = task_allowed ? 0x0040D2F8u : 0xfffffff0u;
  call.r[15] = address;
  call.thumb = 0;
  call.exit = 0;
  call.depth = 0;
  call.budget = 2000000;
  busy = 1;
  fn(&call);
  busy = 0;
  if (task_allowed && call.exit) {
    fprintf(stderr,"PRESENCE_TASK_YIELD entry=%08x pc=%08x exit=%u svc=%u\n",address,call.r[15],call.exit,call.svc);
    task_original = *c;
    memcpy(task_vfp, c->vfp, sizeof(task_vfp));
    task_fpscr = *c->fpscr;
    task_stack = stack;
    memcpy(task_backup, backup, sizeof(task_backup));
    task_address = address;
    memcpy(task_args, args, sizeof(task_args));
    task_active = 1;
    copy_cpu(c, &call);
    memcpy(c->vfp, vfp, sizeof(vfp));
    *c->fpscr = fpscr;
    return 0;
  }
  (void)write_span(c->write_pages, stack, backup, sizeof(backup));
  if (call.exit || call.r[15] != (task_allowed ? 0x0040D2F8u : 0xfffffff0u)) {
    fprintf(stderr,
            "PRESENCE_GUEST_CALL_FAILED entry=%08x pc=%08x exit=%u svc=%u\n",
            address, call.r[15], call.exit, call.svc);
    return 0;
  }
  if (out)
    *out = call.r[0];
  return 1;
}
static int invoke(Context *c, Code fn, uint32_t address, uint32_t a, uint32_t b,
                  uint32_t d, uint32_t *out) {
  const uint32_t args[6] = {a, b, d, 0, 0, 0};
  return invoke_args(c, fn, address, args, out);
}
static int invoke_at(Context *c, uint32_t address, const uint32_t args[6],
                     uint32_t *out) {
  if (!c->host || !c->host->lookup)
    return 0;
  Code fn = c->host->lookup(c, address);
  return fn && invoke_args(c, fn, address, args, out);
}
extern void __real_f_00334ED8(Context *);
void __wrap_f_00334ED8(Context *c) {
  if (enabled() && !busy && remote.active && local.active && !c->thumb &&
      c->r[15] == 0x00334ED8u && c->budget >= 9) {
    if (source_part_count && c->r[1] == source_parts[0]) {
      unsigned submitted = 0;
      for (unsigned i = 0; i < ghost_part_count; ++i) {
        uint32_t free_record = 0, next_record = 0;
        if (!word(c, c->r[0] + 0x28, &free_record) || !free_record ||
            !word(c, free_record + 8, &next_record) || !next_record)
          break;
        submitted += invoke(c, __real_f_00334ED8, 0x00334ED8u, c->r[0],
                            ghost_parts[i], 0, NULL);
      }
      static unsigned reported;
      if (submitted && !reported++)
        fprintf(stderr, "PRESENCE_RENDER_SUBMITTED parts=%u\n", submitted);
    }
  }
  __real_f_00334ED8(c);
}

extern void f_00419DD8(Context *);
extern void f_00417064(Context *);
extern void f_0032A868(Context *);
extern void f_00329B24(Context *);
extern void f_003274B4(Context *);
extern void __real_f_00410BCC(Context *);
static void destroy_node(Context *c, uint32_t node) {
  uint32_t vtable, dtor;
  if (!node || !word(c, node, &vtable) || vtable > UINT32_MAX - 8 ||
      !word(c, vtable + 4, &dtor) || !c->host || !c->host->lookup)
    return;
  Code destroy = c->host->lookup(c, dtor);
  if (destroy && invoke(c, f_00419DD8, 0x0032315Cu, node, 0, 0, NULL))
    (void)invoke(c, destroy, dtor, node, 0, 0, NULL);
}
static void clear_ghost(Context *c) {
  uint32_t root = ghost;
  ghost = 0;
  local.active = 0;
  remote.active = 0;
  if (owned_model) {
    uint32_t object = owned_model, vt = 0, dtor = 0;
    owned_model = 0;
    if (word(c, object, &vt) && word(c, vt + 4, &dtor)) {
      const uint32_t args[6] = {object, 0, 0, 0, 0, 0};
      (void)invoke_at(c, dtor, args, NULL);
    }
  } else {
    for (unsigned i = ghost_part_count; i > 0; --i)
      destroy_node(c, ghost_parts[i - 1]);
    destroy_node(c, root);
  }
  ghost_part_count = 0;
  source_part_count = 0;
  source_node = 0;
  creations = 0;
  appearance_state = 0;
  fprintf(stderr, "PRESENCE_GHOST_RELEASED\n");
}
void __wrap_f_00410BCC(Context *c) {
  uint32_t node = 0;
  if (enabled() && !busy && !c->thumb && c->r[15] == 0x0041854Cu &&
      c->r[0] <= UINT32_MAX - 8 && word(c, c->r[0] + 4, &node) &&
      node == source_node && ghost)
    clear_ghost(c);
  __real_f_00410BCC(c);
}
/* Model resources can be released independently of the movement model. */
extern void __real_f_004B2E04(Context *);
void __wrap_f_004B2E04(Context *c) {
  if (enabled() && !busy && !c->thumb && c->r[15] == 0x0032B1D0u) {
    uint32_t node = c->r[0];
    int ours = node == source_node;
    for (unsigned i = 0; i < source_part_count; ++i)
      ours |= node == source_parts[i];
    if (ours && ghost)
      clear_ghost(c);
    for (unsigned i = 0; i < 2048; ++i)
      if (resources[i].node == node)
        resources[i].node = 0;
  }
  __real_f_004B2E04(c);
}
static int outfit_valid(Context *c, uint32_t manager, uint32_t param,
                        const uint8_t bytes[40]) {
  int16_t v[19];
  memcpy(v, bytes, 38);
  if (v[0] < 0 || v[0] > 1 || bytes[38] > 1 || bytes[39] > 1)
    return 0;
  /* Bounds from the retail savedata converter, plus resource item tables. */
  uint32_t limits = 0;
  if (!word(c, 0x003E67C8u, &limits))
    return 0;
  for (unsigned i = 0; i < 4; ++i) {
    uint8_t index = 0;
    uint32_t count = 0;
    if (!read_span(c->read_pages, limits + i, &index, 1) || index >= 5 ||
        !word(c, limits + 4 + i * 4, &count) || !count || v[index] < 0 ||
        (uint32_t)v[index] >= count)
      return 0;
  }
  uint32_t core = manager + (uint32_t)v[0] * 64, tables = 0;
  if (!word(c, core + 8, &tables))
    return 0;
  for (unsigned i = 0; i < 14; ++i) {
    int item = v[5 + i];
    uint32_t table = 0, count = 0;
    if (item < 0) {
      if (item != -1)
        return 0;
      continue;
    }
    if (!word(c, tables + 4 * i, &table) || !table || !word(c, table, &count) ||
        (uint32_t)item >= count)
      return 0;
    if ((i == 0 || i == 1 || i == 10) && (uint32_t)(item * 2 + 1) >= count)
      return 0;
  }
  const uint32_t args[6] = {core, param, 0, 0, 0, 0};
  uint32_t valid = 0;
  return invoke_at(c, 0x004A5254u, args, &valid) && valid;
}
static int appearance_call(Context *c, uint32_t address, uint32_t a, uint32_t b,
                           uint32_t d, uint32_t e, uint32_t f, uint32_t g,
                           uint32_t *out) {
  const uint32_t args[6] = {a, b, d, e, f, g};
  task_allowed = 1;
  int ok = invoke_at(c, address, args, out);
  task_allowed = 0;
  return ok;
}
static unsigned appearance_sex, appearance_unit;
static uint32_t appearance_constructor, building_model;
static void appearance_fail(Context *c) {
  if (!c->exit)
    appearance_state = 99;
}
static void appearance_step(Context *c, uint32_t local_model,
                            uint32_t local_node) {
  if (!remote.active || !remote.outfit_valid)
    return;
  DressInstance *i = find_dress(local_model);
  if (!i)
    return;
  DressResources *r = dress_record(i->manager);
  if (!r || !r->initialized)
    return;
  uint32_t count_header = 0, count = 0, manager = appearance_block,
           param = manager + 0x180, ret = 0;
  if (!word(c, i->factory + 0x14, &count_header) ||
      !word(c, count_header, &count) || remote.model >= count || remote.model > 1)
    return;
  if (appearance_state == 4 && loading_model == remote.model &&
      !memcmp(loading_outfit, remote.outfit, 40))
    return;
  switch (appearance_state) {
  case 0:
  case 4:
    if (owned_model) {
      Pose a = local, b = remote;
      clear_ghost(c);
      local = a;
      remote = b;
    }
    memcpy(loading_outfit, remote.outfit, 40);
    loading_model = remote.model;
    appearance_state = appearance_block ? 12 : 10;
    return;
  case 10:
    if (!appearance_call(c, 0x00105500u, 0x9800, r->heap, 0, 0, 0, 0,
                         &appearance_block) ||
        !appearance_block) {
      appearance_fail(c);
      return;
    }
    appearance_state = 11;
    return;
  case 11: {
    uint8_t metadata[0x84];
    if (!read_span(c->read_pages, r->manager, metadata, sizeof(metadata)) ||
        !write_span(c->write_pages, manager, metadata, sizeof(metadata)) ||
        !word(c, 0x00414414u, &appearance_constructor)) {
      appearance_fail(c);
      return;
    }
    for (unsigned sex = 0; sex < 2; ++sex) {
      uint32_t units = manager + 0x300 + sex * 14 * 0xb4;
      uint8_t zero[20] = {0};
      (void)write_span(c->write_pages, manager + sex * 64 + 0x24, &units, 4);
      (void)write_span(c->write_pages, manager + sex * 64 + 0x28, zero, 20);
    }
    uint32_t allocator[2]={0,r->heap};
    if(!word(c,i->allocator,&allocator[0])||!write_span(c->write_pages,manager+0x200,allocator,sizeof(allocator))){appearance_fail(c);return;}
    appearance_sex = appearance_unit = 0;
    appearance_state = 13;
    return;
  }
  case 12:
    if (!appearance_call(c, 0x004146C8u, manager, 0, 0, 0, 0, 0, NULL)) {
      appearance_fail(c);
      return;
    }
    appearance_state = 16;
    return;
  case 13: {
    uint32_t unit =
        manager + 0x300 + (appearance_sex * 14 + appearance_unit) * 0xb4;
    if (!appearance_call(c, appearance_constructor, unit, 0, 0, 0, 0, 0,
                         NULL)) {
      appearance_fail(c);
      return;
    }
    appearance_state = 14;
    return;
  }
  case 14: {
    uint32_t original = 0, arcs = 0, arc = 0, animations = 0,
             core = r->manager + appearance_sex * 64;
    if (!word(c, core + 0x24, &original) || !word(c, core + 4, &arcs) ||
        !word(c, arcs + appearance_unit * 4, &arc)) {
      appearance_fail(c);
      return;
    }
    if ((int32_t)arc >= 0) {
      if (!word(c, original + appearance_unit * 0xb4 + 0x10, &animations) ||
          animations > 4096) {
        appearance_fail(c);
        return;
      }
      uint32_t unit =
          manager + 0x300 + (appearance_sex * 14 + appearance_unit) * 0xb4;
      if (!appearance_call(c, 0x00412B10u, unit, r->heap, animations + 1, 0, 0,
                           0, NULL)) {
        appearance_fail(c);
        return;
      }
    }
    if (++appearance_unit == 14) {
      appearance_unit = 0;
      ++appearance_sex;
    }
    appearance_state = appearance_sex == 2 ? 16 : 13;
    return;
  }
  case 16:
    if (!write_span(c->write_pages, param, loading_outfit, 40) ||
        !outfit_valid(c, manager, param, loading_outfit)) {
      fprintf(stderr, "PRESENCE_OUTFIT_REJECTED\n");
      appearance_state = 99;
      return;
    }
    appearance_state = 17;
    return;
  case 17:
    if (!appearance_call(c, 0x0041460Cu, manager, param, 0, 0, 0, 0, NULL)) {
      appearance_fail(c);
      return;
    }
    appearance_state = 1;
    fprintf(stderr, "PRESENCE_OUTFIT_LOADING model=%u\n", loading_model);
    return;
  case 1:
    if (!appearance_call(c, 0x00414568u, manager, param, 0, 0, 0, 0, &ret)) {
      appearance_fail(c);
      return;
    }
    if (ret)
      appearance_state = 18;
    return;
  case 18:
    if (!appearance_call(c, 0x00414724u, manager, manager+0x200, param, 0, 0, 0,
                         NULL)) {
      appearance_fail(c);
      return;
    }
    appearance_state = 2;
    return;
  case 2:
    if (!appearance_call(c, 0x00415C2Cu, manager, manager+0x200, param, 0, 0, 0,
                         &ret)) {
      appearance_fail(c);
      return;
    }
    if (ret)
      appearance_state = 19;
    return;
  case 19:
    if (!appearance_call(c, 0x00105500u, 0xCE8, r->heap, 0, 0, 0, 0,
                         &building_model) ||
        !building_model) {
      appearance_fail(c);
      return;
    }
    appearance_state = 20;
    return;
  case 20:
    if (!appearance_call(c, 0x0040F3D8u, building_model, 0, 0, 0, 0, 0, NULL)) {
      appearance_fail(c);
      return;
    }
    appearance_state = 23;
    return;
  case 23:{
    uint32_t entries=0,resource=0,shader=0;
    if(!word(c,i->factory+0xc,&entries)||!word(c,entries+loading_model*44+0x14,&resource)||!word(c,entries+loading_model*44+0x20,&shader)){appearance_fail(c);return;}
    appearance_state=resource&&shader?21:24;return;
  }
  case 24:
    if(!appearance_call(c,0x004116B0u,i->factory,loading_model,0,0,0,0,NULL)){appearance_fail(c);return;}
    appearance_state=25;return;
  case 25:
    if(!appearance_call(c,0x004A4CA0u,i->factory,loading_model,0,0,0,0,&ret)){appearance_fail(c);return;}
    if(ret)appearance_state=26;return;
  case 26:
    if(!appearance_call(c,0x004113F4u,i->factory,manager+0x200,loading_model,0,0,0,&ret)){appearance_fail(c);return;}
    if(ret)appearance_state=21;return;
  case 21:
    if (!appearance_call(c, 0x00411868u, i->factory, manager+0x200, r->heap,
                         building_model, manager, loading_model, &ret)) {
      appearance_fail(c);
      return;
    }
    if (!ret) {
      appearance_fail(c);
      return;
    }
    appearance_state = 22;
    return;
  case 22: {
    Pose a = local, b = remote;
    if (ghost)
      clear_ghost(c);
    local = a;
    remote = b;
    owned_model = building_model;
    building_model = 0;
    source_node = local_node;
    word(c, owned_model + 4, &ghost);
    ghost_part_count = source_part_count = 0;
    for (unsigned k = 0; k < 14; ++k) {
      uint32_t part = 0, source = 0;
      if (word(c, owned_model + 0x114 + k * 0xd8 + 4, &part) && part)
        ghost_parts[ghost_part_count++] = part;
      if (word(c, local_model + 0x114 + k * 0xd8 + 4, &source) && source)
        source_parts[source_part_count++] = source;
    }
    float scale[3];
    if (read_span(c->read_pages, local_node + 0x2c, scale, 12))
      (void)write_span(c->write_pages, ghost + 0x2c, scale, 12);
    appearance_state = 4;
    creations = 1;
    fprintf(stderr, "PRESENCE_OUTFIT_READY model=%u parts=%u\n", loading_model,
            ghost_part_count);
    return;
  }
  default:
    return;
  }
}
void moon_presence_field(Context *c, uint32_t player) {
  if (!enabled() || busy || task_active)
    return;
  observed_seconds = host_seconds;
  local.active = 0;
  uint32_t model, node;
  if (!player || player > UINT32_MAX - 0xfc ||
      !word(c, player + 0xf8, &model) || !model || model > UINT32_MAX - 8 ||
      !word(c, model + 4, &node) || !node || node > UINT32_MAX - 0x7c)
    return;
  float xyz[3], q[4];
  if (!read_span(c->read_pages, node + 0x20, xyz, sizeof(xyz)) ||
      !read_span(c->read_pages, node + 0x38, q, sizeof(q)))
    return;
  for (unsigned i = 0; i < 3; ++i)
    if (!isfinite(xyz[i]) || fabsf(xyz[i]) > 1000000)
      return;
  for (unsigned i = 0; i < 4; ++i)
    if (!isfinite(q[i]))
      return;
  local = (Pose){1, xyz[0], xyz[1], xyz[2],
                 atan2f(2 * (q[3] * q[1] + q[0] * q[2]),
                        1 - 2 * (q[1] * q[1] + q[0] * q[0]))};
  snapshot_joints(c, node, &local);
  snapshot_appearance(c, model, &local);
  static unsigned reported;
  if (!reported++)
    fprintf(stderr, "PRESENCE_LOCAL node=%08x xyz=%.2f,%.2f,%.2f\n", node,
            xyz[0], xyz[1], xyz[2]);
  if (ghost && node != source_node) {
    remote.active = 0;
    pose_node(c->read_pages, c->write_pages, ghost, remote);
    return;
  }
  appearance_step(c, model, node);
  if (c->exit)
    return;
  if (!ghost && remote.active && !remote.outfit_valid && creations < 1) {
    for (unsigned i = 0; i < 2048; ++i)
      if (resources[i].node == node) {
        ++creations;
        Code factory = resources[i].factory == 0x003286C0u ? __real_f_003286C0
                                                           : __real_f_00328640;
        if (invoke(c, factory, resources[i].factory, resources[i].allocator,
                   resources[i].resource, resources[i].external, &ghost) &&
            ghost) {
          source_node = node;
          uint32_t visible = 0;
          word(c, node + 0xb4, &visible);
          (void)invoke(c, f_00417064, 0x003234C0u, ghost, visible, 0, NULL);
          (void)invoke(c, f_0032A868, 0x003296B0u, ghost, 0, 0, NULL);
          float scale[3];
          if (read_span(c->read_pages, node + 0x2c, scale, sizeof(scale)))
            (void)write_span(c->write_pages, ghost + 0x2c, scale,
                             sizeof(scale));
          fprintf(stderr, "PRESENCE_GHOST_CREATED source=%08x node=%08x\n",
                  node, ghost);
          for (unsigned k = 0; k < 2048 && ghost_part_count < 16; ++k) {
            uint32_t part = resources[k].node, parent = part;
            if (!part || part == node)
              continue;
            unsigned depth = 0;
            while (depth++ < 128 && parent && parent != node) {
              if (!word(c, parent + 0xc, &parent))
                break;
            }
            int shared = resources[k].factory == 0x00328720u &&
                         resources[k].external == node;
            if (parent != node && !shared)
              continue;
            uint32_t copy = 0;
            Code create = shared ? __real_f_00328720
                                 : (resources[k].factory == 0x003286C0u
                                        ? __real_f_003286C0
                                        : __real_f_00328640);
            uint32_t external = shared ? ghost : resources[k].external;
            if (!invoke(c, create, resources[k].factory, resources[k].allocator,
                        resources[k].resource, external, &copy) ||
                !copy)
              continue;
            source_parts[ghost_part_count] = part;
            ghost_parts[ghost_part_count++] = copy;
            source_part_count = ghost_part_count;
            uint8_t srt[40];
            if (read_span(c->read_pages, part + 0x20, srt, sizeof(srt)))
              (void)write_span(c->write_pages, copy + 0x20, srt, sizeof(srt));
            if (parent == node) {
              uint32_t source_parent = 0, source_bones = 0, target_bones = 0,
                       count = 0, target = ghost;
              if (word(c, part + 0xc, &source_parent) &&
                  word(c, node + 0x100, &source_bones) &&
                  word(c, ghost + 0x100, &target_bones) &&
                  word(c, node + 0xd0, &count) &&
                  source_parent >= source_bones &&
                  (source_parent - source_bones) % 0x10c == 0 &&
                  (source_parent - source_bones) / 0x10c < count)
                target = target_bones + (source_parent - source_bones);
              (void)invoke(c, f_003274B4, 0x00324B48u, target, copy, 0, NULL);
            }
            uint32_t visible = 1;
            word(c, part + 0xb4, &visible);
            (void)invoke(c, f_00417064, 0x003234C0u, copy, visible, 0, NULL);
            (void)invoke(c, f_0032A868, 0x003296B0u, copy, 0, 0, NULL);
            fprintf(stderr, "PRESENCE_PART source=%08x clone=%08x\n", part,
                    copy);
          }
        }
        break;
      }
  }

  pose_node(c->read_pages, c->write_pages, ghost, remote);
  if (ghost)
    apply_joints(c, ghost, &remote);
  if (ghost)
    (void)invoke(c, f_00329B24, 0x00329B24u, ghost, 0, 0, NULL);
  for (unsigned i = 0; i < ghost_part_count; ++i)
    (void)invoke(c, f_00329B24, 0x00329B24u, ghost_parts[i], 0, 0, NULL);
}
unsigned moon_presence_abi(void) { return 1; }
