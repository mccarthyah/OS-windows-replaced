#!/usr/bin/env python3
"""The kernel binary is loaded at physical 1MB by stage 2; nothing to pad,
this hook exists so the Makefile can report size."""
import sys, os
p = sys.argv[1]
print('kernel.bin: %d bytes (%d sectors)' % (os.path.getsize(p), (os.path.getsize(p)+511)//512))
