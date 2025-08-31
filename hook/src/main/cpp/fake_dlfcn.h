//
// Created by hiyasame on 2025/8/15.
//

#ifndef ARTMETHODHOOK_FAKE_DLFCN_H
#define ARTMETHODHOOK_FAKE_DLFCN_H

extern "C" {

void *dlopen_ex(const char *filename, int flags);

void *dlsym_ex(void *handle, const char *symbol);

int dlclose_ex(void *handle);

const char *dlerror_ex();

};

#endif //ARTMETHODHOOK_FAKE_DLFCN_H
