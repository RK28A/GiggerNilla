//go:build !windows

package main

import "errors"

func inject(work string) error {
	return errors.New("l'injection ne fonctionne que sous Windows")
}
