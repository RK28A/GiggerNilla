package main

import (
	"archive/zip"
	"bytes"
	"errors"
	"fmt"
	"io"
	"net/http"
	"os"
	"os/exec"
	"path"
	"path/filepath"
	"runtime"
	"strings"
)

type adb struct {
	path   string
	serial string
}

func adbName() string {
	if runtime.GOOS == "windows" {
		return "adb.exe"
	}
	return "adb"
}

func (a *adb) args(args []string) []string {
	if a.serial == "" {
		return args
	}
	return append([]string{"-s", a.serial}, args...)
}

func (a *adb) run(args ...string) (string, error) {
	var out bytes.Buffer
	cmd := exec.Command(a.path, a.args(args)...)
	cmd.Stdout = &out
	cmd.Stderr = &out
	err := cmd.Run()
	text := strings.TrimSpace(out.String())
	if err != nil {
		return text, fmt.Errorf("adb %s: %s", strings.Join(args, " "), text)
	}
	return text, nil
}

func (a *adb) stream(args ...string) error {
	cmd := exec.Command(a.path, a.args(args)...)
	cmd.Stdout = os.Stdout
	cmd.Stderr = os.Stderr
	return cmd.Run()
}

func (a *adb) shell(command string) (string, error) {
	return a.run("shell", command)
}

func (a *adb) selectDevice() error {
	out, err := a.run("devices")
	if err != nil {
		return err
	}
	var ready, pending []string
	for _, line := range strings.Split(out, "\n")[1:] {
		fields := strings.Fields(line)
		if len(fields) < 2 {
			continue
		}
		if fields[1] == "device" {
			ready = append(ready, fields[0])
		} else {
			pending = append(pending, fields[0]+" ("+fields[1]+")")
		}
	}
	if len(ready) == 0 {
		if len(pending) > 0 {
			return errors.New("casque detecte mais non autorise: " + strings.Join(pending, ", ") + ". Mets le casque et accepte le debogage USB")
		}
		return errors.New("aucun casque detecte. Branche le Quest en USB, active le mode developpeur et accepte le debogage USB dans le casque")
	}
	a.serial = ready[0]
	return nil
}

func findADB(work string) (*adb, error) {
	name := adbName()
	candidates := []string{filepath.Join(work, "platform-tools", name)}
	if exe, err := os.Executable(); err == nil {
		candidates = append(candidates, filepath.Join(filepath.Dir(exe), name), filepath.Join(filepath.Dir(exe), "platform-tools", name))
	}
	if local := os.Getenv("LOCALAPPDATA"); local != "" {
		candidates = append(candidates, filepath.Join(local, "Android", "Sdk", "platform-tools", name))
	}
	if found, err := exec.LookPath(name); err == nil {
		candidates = append([]string{found}, candidates...)
	}
	for _, candidate := range candidates {
		if info, err := os.Stat(candidate); err == nil && !info.IsDir() {
			return &adb{path: candidate}, nil
		}
	}
	fmt.Println("adb introuvable, telechargement des platform-tools Google...")
	if err := downloadPlatformTools(work); err != nil {
		return nil, fmt.Errorf("telechargement adb: %w", err)
	}
	return &adb{path: candidates[0]}, nil
}

func downloadPlatformTools(work string) error {
	system := map[string]string{"windows": "windows", "linux": "linux", "darwin": "darwin"}[runtime.GOOS]
	if system == "" {
		return errors.New("systeme non pris en charge")
	}
	resp, err := http.Get("https://dl.google.com/android/repository/platform-tools-latest-" + system + ".zip")
	if err != nil {
		return err
	}
	defer resp.Body.Close()
	if resp.StatusCode != http.StatusOK {
		return errors.New(resp.Status)
	}
	data, err := io.ReadAll(resp.Body)
	if err != nil {
		return err
	}
	zr, err := zip.NewReader(bytes.NewReader(data), int64(len(data)))
	if err != nil {
		return err
	}
	for _, f := range zr.File {
		clean := path.Clean(f.Name)
		if f.FileInfo().IsDir() || !strings.HasPrefix(clean, "platform-tools/") {
			continue
		}
		target := filepath.Join(work, filepath.FromSlash(clean))
		if err := os.MkdirAll(filepath.Dir(target), 0o755); err != nil {
			return err
		}
		body, err := readEntry(f)
		if err != nil {
			return err
		}
		if err := os.WriteFile(target, body, 0o755); err != nil {
			return err
		}
	}
	return nil
}
