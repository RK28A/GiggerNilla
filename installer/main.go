package main

import (
	"bufio"
	_ "embed"
	"errors"
	"fmt"
	"io"
	"os"
	"path"
	"path/filepath"
	"strings"
	"time"
)

const gamePackage = "com.playgilla.gilla"

//go:embed payload/libgnm.so
var payload []byte

//go:embed payload/gnm.dll
var payloadDLL []byte

var (
	stdin     = bufio.NewReader(os.Stdin)
	assumeYes = false
)

func ask(prompt string) string {
	fmt.Print(prompt)
	line, _ := stdin.ReadString('\n')
	return strings.TrimSpace(line)
}

func confirm(prompt string) bool {
	if assumeYes {
		return true
	}
	answer := strings.ToLower(ask(prompt + " (oui/non) : "))
	return answer == "oui" || answer == "o" || answer == "y"
}

func workDir() (string, error) {
	base, err := os.UserCacheDir()
	if err != nil {
		return "", err
	}
	dir := filepath.Join(base, "GiggerNilla")
	return dir, os.MkdirAll(dir, 0o755)
}

func resetDir(dir string) error {
	if err := os.RemoveAll(dir); err != nil {
		return err
	}
	return os.MkdirAll(dir, 0o755)
}

func copyFile(src, dst string) error {
	in, err := os.Open(src)
	if err != nil {
		return err
	}
	defer in.Close()
	out, err := os.Create(dst)
	if err != nil {
		return err
	}
	if _, err := io.Copy(out, in); err != nil {
		out.Close()
		return err
	}
	return out.Close()
}

func listAPKs(dir string) []string {
	files, _ := filepath.Glob(filepath.Join(dir, "*.apk"))
	return files
}

func connect(work string) (*adb, error) {
	a, err := findADB(work)
	if err != nil {
		return nil, err
	}
	if _, err := a.run("start-server"); err != nil {
		return nil, err
	}
	return a, a.selectDevice()
}

func pullGame(a *adb, dir string) ([]string, error) {
	out, err := a.shell("pm path " + gamePackage)
	if err != nil || !strings.Contains(out, "package:") {
		return nil, errors.New("Gilla n'est pas installe sur le casque")
	}
	if err := resetDir(dir); err != nil {
		return nil, err
	}
	var files []string
	for _, line := range strings.Split(out, "\n") {
		remote := strings.TrimSpace(strings.TrimPrefix(strings.TrimSpace(line), "package:"))
		if remote == "" {
			continue
		}
		local := filepath.Join(dir, path.Base(remote))
		fmt.Println("recuperation de", path.Base(remote))
		if _, err := a.run("pull", remote, local); err != nil {
			return nil, err
		}
		files = append(files, local)
	}
	return files, nil
}

func buildModded(work string, sources []string) ([]string, error) {
	s, err := loadSigner(work)
	if err != nil {
		return nil, err
	}
	outDir := filepath.Join(work, "out")
	if err := resetDir(outDir); err != nil {
		return nil, err
	}
	var outputs []string
	injected := false
	for _, src := range sources {
		dst := filepath.Join(outDir, filepath.Base(src))
		result, err := patchAPK(src, dst, payload)
		if err != nil {
			return nil, fmt.Errorf("%s: %w", filepath.Base(src), err)
		}
		if result != "copie" {
			injected = true
		}
		fmt.Printf("%s: %s\n", filepath.Base(src), result)
		if err := s.sign(dst); err != nil {
			return nil, fmt.Errorf("signature de %s: %w", filepath.Base(src), err)
		}
		outputs = append(outputs, dst)
	}
	if !injected {
		return nil, errors.New("aucune lib arm64 trouvee dans le jeu")
	}
	return outputs, nil
}

func installAPKs(a *adb, files []string, replace bool) error {
	args := []string{"install"}
	if len(files) > 1 {
		args = []string{"install-multiple"}
	}
	if replace {
		args = append(args, "-r")
	}
	args = append(args, "-g")
	_, err := a.run(append(args, files...)...)
	return err
}

func obbPath() string { return "/sdcard/Android/obb/" + gamePackage }

func backupOBB(a *adb, work string) (bool, error) {
	if out, _ := a.shell("ls " + obbPath()); out == "" || strings.Contains(out, "No such file") {
		return false, nil
	}
	dir := filepath.Join(work, "obb")
	if err := resetDir(dir); err != nil {
		return false, err
	}
	fmt.Println("sauvegarde des fichiers OBB")
	_, err := a.run("pull", obbPath(), dir)
	return err == nil, err
}

func restoreOBB(a *adb, work string) error {
	fmt.Println("restauration des fichiers OBB")
	_, err := a.run("push", filepath.Join(work, "obb", gamePackage), "/sdcard/Android/obb/")
	return err
}

func cleanInstall(a *adb, work string, files []string) error {
	hasOBB, err := backupOBB(a, work)
	if err != nil {
		return err
	}
	fmt.Println("desinstallation de la version actuelle")
	if _, err := a.run("uninstall", gamePackage); err != nil {
		return err
	}
	fmt.Println("installation")
	if err := installAPKs(a, files, false); err != nil {
		return err
	}
	if hasOBB {
		return restoreOBB(a, work)
	}
	return nil
}

func install(work string) error {
	a, err := connect(work)
	if err != nil {
		return err
	}
	pulled, err := pullGame(a, filepath.Join(work, "pulled"))
	if err != nil {
		return err
	}
	modded := false
	for _, file := range pulled {
		if m, err := apkIsModded(file); err != nil {
			return err
		} else if m {
			modded = true
		}
	}
	if !modded {
		original := filepath.Join(work, "original")
		if err := resetDir(original); err != nil {
			return err
		}
		for _, file := range pulled {
			if err := copyFile(file, filepath.Join(original, filepath.Base(file))); err != nil {
				return err
			}
		}
		fmt.Println("jeu d'origine sauvegarde dans", original)
	}
	outputs, err := buildModded(work, pulled)
	if err != nil {
		return err
	}
	if modded {
		fmt.Println("mise a jour du mod")
		if err := installAPKs(a, outputs, true); err == nil {
			fmt.Println("mod mis a jour")
			return nil
		}
	}
	fmt.Println()
	fmt.Println("Le jeu doit etre desinstalle puis reinstalle avec une nouvelle signature.")
	fmt.Println("Les donnees locales du jeu sur le casque (sauvegardes, reglages) seront perdues.")
	if !confirm("Continuer ?") {
		return errors.New("annule")
	}
	if err := cleanInstall(a, work, outputs); err != nil {
		return err
	}
	fmt.Println("mod installe. Lance Gilla dans le casque, bouton A pour ouvrir le menu.")
	return nil
}

func restore(work string) error {
	originals := listAPKs(filepath.Join(work, "original"))
	if len(originals) == 0 {
		return errors.New("aucune sauvegarde du jeu d'origine sur ce PC")
	}
	a, err := connect(work)
	if err != nil {
		return err
	}
	fmt.Println("Le jeu modde sera desinstalle et la version d'origine reinstallee.")
	fmt.Println("Les donnees locales du jeu sur le casque seront perdues.")
	if !confirm("Continuer ?") {
		return errors.New("annule")
	}
	if err := cleanInstall(a, work, originals); err != nil {
		return err
	}
	fmt.Println("jeu d'origine restaure")
	return nil
}

func logs(work string) error {
	a, err := connect(work)
	if err != nil {
		return err
	}
	fmt.Println("logs du mod (Ctrl+C pour arreter)")
	return a.stream("logcat", "-s", "GiggerNilla:V")
}

func patchLocal(work, src, dst string) error {
	s, err := loadSigner(work)
	if err != nil {
		return err
	}
	result, err := patchAPK(src, dst, payload)
	if err != nil {
		return err
	}
	fmt.Println(result)
	return s.sign(dst)
}

func followLog(work string) error {
	file := filepath.Join(work, "mod.log")
	fmt.Println("logs du mod (Ctrl+C pour arreter)")
	var offset int64
	for {
		if f, err := os.Open(file); err == nil {
			if info, err := f.Stat(); err == nil && info.Size() < offset {
				offset = 0
			}
			if _, err := f.Seek(offset, io.SeekStart); err == nil {
				n, _ := io.Copy(os.Stdout, f)
				offset += n
			}
			f.Close()
		}
		time.Sleep(500 * time.Millisecond)
	}
}

func run(work string, args []string) error {
	switch args[0] {
	case "inject":
		return inject(work)
	case "pclogs":
		return followLog(work)
	case "install":
		return install(work)
	case "restore":
		return restore(work)
	case "logs":
		return logs(work)
	case "patch":
		if len(args) != 3 {
			return errors.New("usage: patch <entree.apk> <sortie.apk>")
		}
		return patchLocal(work, args[1], args[2])
	}
	return errors.New("commande inconnue: " + args[0])
}

func interactive(work string) {
	if err := inject(work); err != nil {
		fmt.Println(err)
	}
	for {
		fmt.Println()
		fmt.Println("GiggerNilla")
		fmt.Println("  1  Injecter le mod dans le jeu (PC)")
		fmt.Println("  2  Voir les logs du mod (PC)")
		fmt.Println("  3  Casque : installer le mod dans l'APK")
		fmt.Println("  4  Casque : restaurer le jeu d'origine")
		fmt.Println("  5  Casque : voir les logs du mod")
		fmt.Println("  6  Quitter")
		command := map[string]string{"1": "inject", "2": "pclogs", "3": "install", "4": "restore", "5": "logs"}[ask("> ")]
		if command == "" {
			return
		}
		if err := run(work, []string{command}); err != nil {
			fmt.Println("erreur:", err)
		}
	}
}

func main() {
	work, err := workDir()
	if err != nil {
		fmt.Println("erreur:", err)
		os.Exit(1)
	}
	var args []string
	for _, arg := range os.Args[1:] {
		if arg == "-y" {
			assumeYes = true
		} else {
			args = append(args, arg)
		}
	}
	if len(args) == 0 {
		interactive(work)
		return
	}
	if err := run(work, args); err != nil {
		fmt.Println("erreur:", err)
		os.Exit(1)
	}
}
