// Runs the ROM -> zelda3_assets.dat extractor (pure Python) in an embedded CPython.
// Everything stays on device; the ROM is only held in memory.
#undef __ANDROID__   // Python's headers pick platform behaviour from this macro
#include <Python/Python.h>
#include <stdio.h>
#include <string.h>

static int g_inited;

static void copy_err(char *err, size_t n, const char *msg) { if (err && n) { strncpy(err, msg, n - 1); err[n - 1] = 0; } }

static int fetch_exception(char *err, size_t n) {
  PyObject *t, *v, *tb;
  PyErr_Fetch(&t, &v, &tb);
  PyErr_NormalizeException(&t, &v, &tb);
  const char *m = "Python error";
  PyObject *s = v ? PyObject_Str(v) : NULL;
  if (s) { const char *u = PyUnicode_AsUTF8(s); if (u) m = u; }
  copy_err(err, n, m);
  Py_XDECREF(s); Py_XDECREF(t); Py_XDECREF(v); Py_XDECREF(tb);
  return -1;
}

static int init_python(const char *bundle, char *err, size_t en) {
  if (g_inited) return 0;
  char home[1024], lib[1100], dyn[1200], site[1200], app[1100];
  snprintf(home, sizeof home, "%s/python", bundle);
  snprintf(lib, sizeof lib, "%s/lib/python3.13", home);
  snprintf(dyn, sizeof dyn, "%s/lib-dynload", lib);
  snprintf(site, sizeof site, "%s/site-packages", lib);
  snprintf(app, sizeof app, "%s/app", bundle);
  PyConfig cfg;
  PyConfig_InitIsolatedConfig(&cfg);
  cfg.write_bytecode = 0;
  cfg.install_signal_handlers = 0;
  PyStatus st = PyConfig_SetBytesString(&cfg, &cfg.home, home);
  if (PyStatus_Exception(st)) goto fail;
  cfg.module_search_paths_set = 1;
  const char *paths[] = { lib, dyn, site, app };
  for (int i = 0; i < 4; i++) {
    wchar_t *w = Py_DecodeLocale(paths[i], NULL);
    st = PyWideStringList_Append(&cfg.module_search_paths, w);
    PyMem_RawFree(w);
    if (PyStatus_Exception(st)) goto fail;
  }
  st = Py_InitializeFromConfig(&cfg);
  PyConfig_Clear(&cfg);
  if (PyStatus_Exception(st)) { copy_err(err, en, st.err_msg ? st.err_msg : "Python init failed"); return -1; }
  g_inited = 1;
  return 0;
fail:
  copy_err(err, en, st.err_msg ? st.err_msg : "Python config failed");
  PyConfig_Clear(&cfg);
  return -1;
}

// Returns 0 on success (assets written to outPath). Call from one dedicated thread.
int ios_PythonExtract(const char *bundle, const unsigned char *rom, size_t len, const char *cacheDir,
                      const char *outPath, char *err, size_t errLen) {
  if (init_python(bundle, err, errLen) != 0) return -1;
  PyGILState_STATE gs = PyGILState_Ensure();
  int rc = -1;
  PyObject *mod = PyImport_ImportModule("ooc_rom_extract");
  if (!mod) { rc = fetch_exception(err, errLen); goto done; }
  PyObject *romObj = PyBytes_FromStringAndSize((const char *)rom, (Py_ssize_t)len);
  PyObject *res = PyObject_CallMethod(mod, "extract", "Os", romObj, cacheDir);
  Py_XDECREF(romObj);
  if (!res) { rc = fetch_exception(err, errLen); Py_DECREF(mod); goto done; }
  char *buf; Py_ssize_t blen;
  if (PyBytes_AsStringAndSize(res, &buf, &blen) == 0) {
    FILE *f = fopen(outPath, "wb");
    if (f && fwrite(buf, 1, (size_t)blen, f) == (size_t)blen) rc = 0; else copy_err(err, errLen, "Could not write the game data file");
    if (f) fclose(f);
  } else rc = fetch_exception(err, errLen);
  Py_DECREF(res); Py_DECREF(mod);
done:
  PyGILState_Release(gs);
  return rc;
}
