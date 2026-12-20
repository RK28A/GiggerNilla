package main

import (
	"bytes"
	"encoding/binary"
	"errors"
)

const (
	ptLoad       = 1
	ptDynamic    = 2
	dtNeeded     = 1
	dtStrtab     = 5
	dtVerneed    = 0x6ffffffe
	dtVerneedNum = 0x6fffffff
)

type elfLoad struct {
	offset, vaddr, size uint64
}

type elfImage struct {
	data       []byte
	loads      []elfLoad
	needed     []uint64
	strtab     uint64
	verneed    uint64
	verneedNum uint64
}

var errNotELF = errors.New("fichier ELF 64 bits attendu")

func parseELF(data []byte) (*elfImage, error) {
	le := binary.LittleEndian
	if len(data) < 64 || !bytes.Equal(data[:4], []byte{0x7f, 'E', 'L', 'F'}) || data[4] != 2 || data[5] != 1 {
		return nil, errNotELF
	}
	img := &elfImage{data: data}
	phoff := le.Uint64(data[32:])
	phentsize := uint64(le.Uint16(data[54:]))
	phnum := uint64(le.Uint16(data[56:]))
	if phentsize < 56 || phoff+phentsize*phnum > uint64(len(data)) {
		return nil, errNotELF
	}
	var dynOff, dynSize uint64
	for i := uint64(0); i < phnum; i++ {
		ph := data[phoff+i*phentsize:]
		offset, vaddr, filesz := le.Uint64(ph[8:]), le.Uint64(ph[16:]), le.Uint64(ph[32:])
		switch le.Uint32(ph) {
		case ptLoad:
			img.loads = append(img.loads, elfLoad{offset, vaddr, filesz})
		case ptDynamic:
			dynOff, dynSize = offset, filesz
		}
	}
	if dynSize == 0 || dynOff+dynSize > uint64(len(data)) {
		return nil, errors.New("segment dynamique absent")
	}
	var strtabAddr, verneedAddr uint64
	for off := dynOff; off+16 <= dynOff+dynSize; off += 16 {
		tag, val := le.Uint64(data[off:]), le.Uint64(data[off+8:])
		if tag == 0 {
			break
		}
		switch tag {
		case dtNeeded:
			img.needed = append(img.needed, val)
		case dtStrtab:
			strtabAddr = val
		case dtVerneed:
			verneedAddr = val
		case dtVerneedNum:
			img.verneedNum = val
		}
	}
	var ok bool
	if img.strtab, ok = img.fileOffset(strtabAddr); !ok {
		return nil, errors.New("table de chaines introuvable")
	}
	if verneedAddr != 0 {
		if img.verneed, ok = img.fileOffset(verneedAddr); !ok {
			img.verneedNum = 0
		}
	}
	return img, nil
}

func (e *elfImage) fileOffset(vaddr uint64) (uint64, bool) {
	for _, l := range e.loads {
		if vaddr >= l.vaddr && vaddr < l.vaddr+l.size {
			return l.offset + vaddr - l.vaddr, true
		}
	}
	return 0, false
}

func (e *elfImage) str(index uint64) string {
	start := e.strtab + index
	if start >= uint64(len(e.data)) {
		return ""
	}
	end := bytes.IndexByte(e.data[start:], 0)
	if end < 0 {
		return ""
	}
	return string(e.data[start : start+uint64(end)])
}

func (e *elfImage) neededNames() []string {
	names := make([]string, 0, len(e.needed))
	for _, index := range e.needed {
		names = append(names, e.str(index))
	}
	return names
}

func (e *elfImage) renameNeeded(from, to string) bool {
	if len(from) != len(to) {
		return false
	}
	targets := map[uint64]bool{}
	for _, index := range e.needed {
		if e.str(index) == from {
			targets[index] = true
		}
	}
	if len(targets) == 0 {
		return false
	}
	le := binary.LittleEndian
	off := e.verneed
	for i := uint64(0); i < e.verneedNum && off+16 <= uint64(len(e.data)); i++ {
		file := uint64(le.Uint32(e.data[off+4:]))
		if e.str(file) == from {
			targets[file] = true
		}
		next := uint64(le.Uint32(e.data[off+12:]))
		if next == 0 {
			break
		}
		off += next
	}
	for index := range targets {
		copy(e.data[e.strtab+index:], to)
	}
	return true
}
