package main

import (
	"archive/zip"
	"bytes"
	"compress/flate"
	"encoding/binary"
	"errors"
	"fmt"
	"hash/crc32"
	"io"
	"os"
	"path"
	"sort"
	"strings"
)

const (
	libDir     = "lib/arm64-v8a/"
	modLib     = "libgnm.so"
	hostNeeded = "liblog.so"
	pageAlign  = 16384
)

var hostOrder = []string{"libmain.so", "libunity.so", "libil2cpp.so"}

type countingWriter struct {
	w io.Writer
	n int64
}

func (c *countingWriter) Write(p []byte) (int, error) {
	n, err := c.w.Write(p)
	c.n += int64(n)
	return n, err
}

func isSignatureFile(name string) bool {
	if !strings.HasPrefix(name, "META-INF/") || strings.Count(name, "/") != 1 {
		return false
	}
	upper := strings.ToUpper(name)
	for _, suffix := range []string{".SF", ".RSA", ".DSA", ".EC", "/MANIFEST.MF"} {
		if strings.HasSuffix(upper, suffix) {
			return true
		}
	}
	return false
}

func alignmentFor(name string) int64 {
	if strings.HasSuffix(name, ".so") {
		return pageAlign
	}
	return 4
}

func alignExtra(offset int64, name string) []byte {
	align := alignmentFor(name)
	base := offset + 30 + int64(len(name))
	if base%align == 0 {
		return nil
	}
	pad := (align - (base+6)%align) % align
	extra := make([]byte, 6+pad)
	binary.LittleEndian.PutUint16(extra[0:], 0xd935)
	binary.LittleEndian.PutUint16(extra[2:], uint16(2+pad))
	binary.LittleEndian.PutUint16(extra[4:], uint16(align))
	return extra
}

func readEntry(f *zip.File) ([]byte, error) {
	r, err := f.Open()
	if err != nil {
		return nil, err
	}
	defer r.Close()
	return io.ReadAll(r)
}

type apkWriter struct {
	cw *countingWriter
	zw *zip.Writer
}

func (a *apkWriter) copyRaw(f *zip.File) error {
	fh := f.FileHeader
	fh.Extra = nil
	fh.Flags &^= 0x8
	if fh.Method == zip.Store {
		if err := a.zw.Flush(); err != nil {
			return err
		}
		fh.Extra = alignExtra(a.cw.n, fh.Name)
	}
	w, err := a.zw.CreateRaw(&fh)
	if err != nil {
		return err
	}
	r, err := f.OpenRaw()
	if err != nil {
		return err
	}
	_, err = io.Copy(w, r)
	return err
}

func (a *apkWriter) put(name string, data []byte, method uint16) error {
	fh := zip.FileHeader{
		Name:               name,
		Method:             method,
		CreatorVersion:     20,
		ReaderVersion:      20,
		ModifiedDate:       0x5021,
		CRC32:              crc32.ChecksumIEEE(data),
		UncompressedSize64: uint64(len(data)),
	}
	body := data
	if method == zip.Deflate {
		var buf bytes.Buffer
		fw, err := flate.NewWriter(&buf, flate.DefaultCompression)
		if err != nil {
			return err
		}
		if _, err := fw.Write(data); err != nil {
			return err
		}
		if err := fw.Close(); err != nil {
			return err
		}
		body = buf.Bytes()
	} else {
		if err := a.zw.Flush(); err != nil {
			return err
		}
		fh.Extra = alignExtra(a.cw.n, name)
	}
	fh.CompressedSize64 = uint64(len(body))
	w, err := a.zw.CreateRaw(&fh)
	if err != nil {
		return err
	}
	_, err = w.Write(body)
	return err
}

func rewriteAPK(src, dst string, replace, add map[string][]byte) error {
	zr, err := zip.OpenReader(src)
	if err != nil {
		return err
	}
	defer zr.Close()
	out, err := os.Create(dst)
	if err != nil {
		return err
	}
	defer out.Close()
	cw := &countingWriter{w: out}
	a := &apkWriter{cw: cw, zw: zip.NewWriter(cw)}
	for _, f := range zr.File {
		if isSignatureFile(f.Name) {
			continue
		}
		if _, dup := add[f.Name]; dup {
			continue
		}
		if data, ok := replace[f.Name]; ok {
			err = a.put(f.Name, data, f.Method)
		} else {
			err = a.copyRaw(f)
		}
		if err != nil {
			return fmt.Errorf("%s: %w", f.Name, err)
		}
	}
	names := make([]string, 0, len(add))
	for name := range add {
		names = append(names, name)
	}
	sort.Strings(names)
	for _, name := range names {
		if err := a.put(name, add[name], zip.Store); err != nil {
			return fmt.Errorf("%s: %w", name, err)
		}
	}
	if err := a.zw.Close(); err != nil {
		return err
	}
	return out.Close()
}

type apkInfo struct {
	libs   map[string]*zip.File
	modded bool
}

func inspectAPK(zr *zip.Reader) apkInfo {
	info := apkInfo{libs: map[string]*zip.File{}}
	for _, f := range zr.File {
		if strings.HasPrefix(f.Name, libDir) && strings.HasSuffix(f.Name, ".so") {
			info.libs[path.Base(f.Name)] = f
		}
	}
	_, info.modded = info.libs[modLib]
	return info
}

func apkIsModded(src string) (bool, error) {
	zr, err := zip.OpenReader(src)
	if err != nil {
		return false, err
	}
	defer zr.Close()
	return inspectAPK(&zr.Reader).modded, nil
}

func hostCandidates(libs map[string]*zip.File) []string {
	var names []string
	seen := map[string]bool{}
	for _, name := range hostOrder {
		if _, ok := libs[name]; ok {
			names = append(names, name)
			seen[name] = true
		}
	}
	var rest []string
	for name := range libs {
		if !seen[name] {
			rest = append(rest, name)
		}
	}
	sort.Strings(rest)
	return append(names, rest...)
}

func patchAPK(src, dst string, payload []byte) (string, error) {
	zr, err := zip.OpenReader(src)
	if err != nil {
		return "", err
	}
	info := inspectAPK(&zr.Reader)
	replace := map[string][]byte{}
	add := map[string][]byte{}
	result := "copie"
	switch {
	case len(info.libs) == 0:
	case info.modded:
		replace[libDir+modLib] = payload
		result = "mod mis a jour"
	default:
		host := ""
		for _, name := range hostCandidates(info.libs) {
			data, err := readEntry(info.libs[name])
			if err != nil {
				zr.Close()
				return "", err
			}
			img, err := parseELF(data)
			if err != nil || !img.renameNeeded(hostNeeded, modLib) {
				continue
			}
			replace[libDir+name] = data
			host = name
			break
		}
		if host == "" {
			zr.Close()
			return "", errors.New("aucune lib du jeu ne depend de " + hostNeeded)
		}
		add[libDir+modLib] = payload
		result = "mod ajoute via " + host
	}
	zr.Close()
	return result, rewriteAPK(src, dst, replace, add)
}
