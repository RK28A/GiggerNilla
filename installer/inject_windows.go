//go:build windows

package main

import (
	"crypto/sha256"
	"encoding/hex"
	"errors"
	"fmt"
	"os"
	"path/filepath"
	"strconv"
	"strings"
	"syscall"
	"unsafe"
)

const (
	snapProcess  = 0x2
	snapModule   = 0x8
	snapModule32 = 0x10
	processAll   = 0x2 | 0x8 | 0x10 | 0x20 | 0x400
	memCommit    = 0x3000
	memRelease   = 0x8000
	pageRW       = 0x4
	invalid      = ^uintptr(0)
)

var (
	kernel32               = syscall.NewLazyDLL("kernel32.dll")
	procSnapshot           = kernel32.NewProc("CreateToolhelp32Snapshot")
	procProcessFirst       = kernel32.NewProc("Process32FirstW")
	procProcessNext        = kernel32.NewProc("Process32NextW")
	procModuleFirst        = kernel32.NewProc("Module32FirstW")
	procModuleNext         = kernel32.NewProc("Module32NextW")
	procOpenProcess        = kernel32.NewProc("OpenProcess")
	procIsWow64            = kernel32.NewProc("IsWow64Process")
	procVirtualAllocEx     = kernel32.NewProc("VirtualAllocEx")
	procVirtualFreeEx      = kernel32.NewProc("VirtualFreeEx")
	procWriteProcessMemory = kernel32.NewProc("WriteProcessMemory")
	procCreateRemoteThread = kernel32.NewProc("CreateRemoteThread")
	procWaitForSingle      = kernel32.NewProc("WaitForSingleObject")
	procGetExitCodeThread  = kernel32.NewProc("GetExitCodeThread")
	procCloseHandle        = kernel32.NewProc("CloseHandle")
	procLoadLibrary        = kernel32.NewProc("LoadLibraryW")
)

type processEntry struct {
	size       uint32
	usage      uint32
	pid        uint32
	heap       uintptr
	module     uint32
	threads    uint32
	parent     uint32
	priority   int32
	flags      uint32
	executable [260]uint16
}

type moduleEntry struct {
	size        uint32
	module      uint32
	pid         uint32
	globalUsage uint32
	procUsage   uint32
	base        uintptr
	baseSize    uint32
	handle      uintptr
	name        [256]uint16
	path        [260]uint16
}

type game struct {
	pid    uint32
	name   string
	loaded bool
}

func closeHandle(h uintptr) { procCloseHandle.Call(h) }

func moduleNames(pid uint32) []string {
	var snap uintptr
	for attempt := 0; attempt < 5; attempt++ {
		snap, _, _ = procSnapshot.Call(snapModule|snapModule32, uintptr(pid))
		if snap != invalid {
			break
		}
	}
	if snap == invalid {
		return nil
	}
	defer closeHandle(snap)
	var names []string
	var entry moduleEntry
	entry.size = uint32(unsafe.Sizeof(entry))
	ok, _, _ := procModuleFirst.Call(snap, uintptr(unsafe.Pointer(&entry)))
	for ok != 0 {
		names = append(names, syscall.UTF16ToString(entry.name[:]))
		ok, _, _ = procModuleNext.Call(snap, uintptr(unsafe.Pointer(&entry)))
	}
	return names
}

func findGames() []game {
	snap, _, _ := procSnapshot.Call(snapProcess, 0)
	if snap == invalid {
		return nil
	}
	defer closeHandle(snap)
	var games []game
	var entry processEntry
	entry.size = uint32(unsafe.Sizeof(entry))
	ok, _, _ := procProcessFirst.Call(snap, uintptr(unsafe.Pointer(&entry)))
	for ok != 0 {
		g := game{pid: entry.pid, name: syscall.UTF16ToString(entry.executable[:])}
		unity := false
		for _, module := range moduleNames(entry.pid) {
			lower := strings.ToLower(module)
			if lower == "gameassembly.dll" {
				unity = true
			}
			if strings.HasPrefix(lower, "gnm-") {
				g.loaded = true
			}
		}
		if unity {
			games = append(games, g)
		}
		ok, _, _ = procProcessNext.Call(snap, uintptr(unsafe.Pointer(&entry)))
	}
	return games
}

func chooseGame(games []game) (game, error) {
	var named []game
	for _, g := range games {
		if strings.Contains(strings.ToLower(g.name), "gilla") {
			named = append(named, g)
		}
	}
	if len(named) == 1 {
		return named[0], nil
	}
	if len(games) == 0 {
		return game{}, errors.New("aucun jeu Unity en cours sur ce PC. Lance Gilla puis reessaie")
	}
	fmt.Println("Jeux Unity en cours sur ce PC :")
	for i, g := range games {
		fmt.Printf("  %d  %s (pid %d)\n", i+1, g.name, g.pid)
	}
	index, err := strconv.Atoi(ask("Lequel est Gilla ? (numero, vide pour annuler) : "))
	if err != nil || index < 1 || index > len(games) {
		return game{}, errors.New("annule")
	}
	return games[index-1], nil
}

func extractDLL(work string) (string, error) {
	sum := sha256.Sum256(payloadDLL)
	target := filepath.Join(work, "gnm-"+hex.EncodeToString(sum[:4])+".dll")
	if info, err := os.Stat(target); err == nil && info.Size() == int64(len(payloadDLL)) {
		return target, nil
	}
	return target, os.WriteFile(target, payloadDLL, 0o644)
}

func loadInto(pid uint32, dll string) error {
	process, _, err := procOpenProcess.Call(processAll, 0, uintptr(pid))
	if process == 0 {
		return fmt.Errorf("ouverture du processus refusee: %v", err)
	}
	defer closeHandle(process)
	var wow int32
	procIsWow64.Call(process, uintptr(unsafe.Pointer(&wow)))
	if wow != 0 {
		return errors.New("le jeu est en 32 bits, non pris en charge")
	}
	path, convErr := syscall.UTF16FromString(dll)
	if convErr != nil {
		return convErr
	}
	size := uintptr(len(path) * 2)
	remote, _, err := procVirtualAllocEx.Call(process, 0, size, memCommit, pageRW)
	if remote == 0 {
		return fmt.Errorf("allocation dans le jeu: %v", err)
	}
	defer procVirtualFreeEx.Call(process, remote, 0, memRelease)
	var written uintptr
	ok, _, err := procWriteProcessMemory.Call(process, remote, uintptr(unsafe.Pointer(&path[0])), size, uintptr(unsafe.Pointer(&written)))
	if ok == 0 || written != size {
		return fmt.Errorf("ecriture dans le jeu: %v", err)
	}
	thread, _, err := procCreateRemoteThread.Call(process, 0, 0, procLoadLibrary.Addr(), remote, 0, 0)
	if thread == 0 {
		return fmt.Errorf("creation du thread dans le jeu: %v", err)
	}
	defer closeHandle(thread)
	if wait, _, _ := procWaitForSingle.Call(thread, 15000); wait != 0 {
		return errors.New("le jeu n'a pas repondu")
	}
	var code uint32
	procGetExitCodeThread.Call(thread, uintptr(unsafe.Pointer(&code)))
	if code == 0 {
		return errors.New("le jeu a refuse de charger la DLL")
	}
	return nil
}

func inject(work string) error {
	target, err := chooseGame(findGames())
	if err != nil {
		return err
	}
	if target.loaded {
		return errors.New("le mod est deja charge dans " + target.name + ". Relance le jeu pour le recharger")
	}
	dll, err := extractDLL(work)
	if err != nil {
		return err
	}
	os.Remove(filepath.Join(work, "mod.log"))
	if err := loadInto(target.pid, dll); err != nil {
		return err
	}
	fmt.Printf("mod injecte dans %s (pid %d). Bouton A pour ouvrir le menu.\n", target.name, target.pid)
	return nil
}
