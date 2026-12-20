package main

import (
	"bytes"
	"crypto"
	"crypto/rand"
	"crypto/rsa"
	"crypto/sha256"
	"crypto/x509"
	"crypto/x509/pkix"
	"encoding/binary"
	"encoding/pem"
	"errors"
	"io"
	"math/big"
	"os"
	"path/filepath"
	"time"
)

const (
	sigRSAPKCS1SHA256 = 0x0103
	v2BlockID         = 0x7109871a
	chunkSize         = 1 << 20
	eocdMagic         = 0x06054b50
	sigBlockMagic     = "APK Sig Block 42"
)

type signer struct {
	key  *rsa.PrivateKey
	cert []byte
}

func loadSigner(dir string) (*signer, error) {
	keyPath := filepath.Join(dir, "signing.key")
	certPath := filepath.Join(dir, "signing.crt")
	keyPEM, keyErr := os.ReadFile(keyPath)
	certPEM, certErr := os.ReadFile(certPath)
	if keyErr == nil && certErr == nil {
		keyBlock, _ := pem.Decode(keyPEM)
		certBlock, _ := pem.Decode(certPEM)
		if keyBlock != nil && certBlock != nil {
			if key, err := x509.ParsePKCS1PrivateKey(keyBlock.Bytes); err == nil {
				return &signer{key: key, cert: certBlock.Bytes}, nil
			}
		}
	}
	key, err := rsa.GenerateKey(rand.Reader, 2048)
	if err != nil {
		return nil, err
	}
	serial, err := rand.Int(rand.Reader, new(big.Int).Lsh(big.NewInt(1), 62))
	if err != nil {
		return nil, err
	}
	template := &x509.Certificate{
		SerialNumber: serial,
		Subject:      pkix.Name{CommonName: "GiggerNilla"},
		NotBefore:    time.Now().Add(-24 * time.Hour),
		NotAfter:     time.Now().AddDate(30, 0, 0),
	}
	cert, err := x509.CreateCertificate(rand.Reader, template, template, &key.PublicKey, key)
	if err != nil {
		return nil, err
	}
	keyOut := pem.EncodeToMemory(&pem.Block{Type: "RSA PRIVATE KEY", Bytes: x509.MarshalPKCS1PrivateKey(key)})
	certOut := pem.EncodeToMemory(&pem.Block{Type: "CERTIFICATE", Bytes: cert})
	if err := os.WriteFile(keyPath, keyOut, 0o600); err != nil {
		return nil, err
	}
	if err := os.WriteFile(certPath, certOut, 0o644); err != nil {
		return nil, err
	}
	return &signer{key: key, cert: cert}, nil
}

func prefixed(parts ...[]byte) []byte {
	total := 0
	for _, p := range parts {
		total += len(p)
	}
	out := make([]byte, 4, 4+total)
	binary.LittleEndian.PutUint32(out, uint32(total))
	for _, p := range parts {
		out = append(out, p...)
	}
	return out
}

func u32(v uint32) []byte {
	b := make([]byte, 4)
	binary.LittleEndian.PutUint32(b, v)
	return b
}

func u64(v uint64) []byte {
	b := make([]byte, 8)
	binary.LittleEndian.PutUint64(b, v)
	return b
}

func chunkDigests(r io.Reader, size int64, out *[]byte) error {
	buf := make([]byte, chunkSize)
	for remaining := size; remaining > 0; {
		n := int64(chunkSize)
		if remaining < n {
			n = remaining
		}
		if _, err := io.ReadFull(r, buf[:n]); err != nil {
			return err
		}
		h := sha256.New()
		h.Write([]byte{0xa5})
		h.Write(u32(uint32(n)))
		h.Write(buf[:n])
		*out = h.Sum(*out)
		remaining -= n
	}
	return nil
}

func findEOCD(tail []byte) int {
	for i := len(tail) - 22; i >= 0; i-- {
		if binary.LittleEndian.Uint32(tail[i:]) == eocdMagic && int(binary.LittleEndian.Uint16(tail[i+20:])) == len(tail)-i-22 {
			return i
		}
	}
	return -1
}

func (s *signer) sign(apk string) error {
	f, err := os.OpenFile(apk, os.O_RDWR, 0)
	if err != nil {
		return err
	}
	defer f.Close()
	stat, err := f.Stat()
	if err != nil {
		return err
	}
	tailSize := stat.Size()
	if tailSize > 65557 {
		tailSize = 65557
	}
	tail := make([]byte, tailSize)
	if _, err := f.ReadAt(tail, stat.Size()-tailSize); err != nil {
		return err
	}
	eocdIndex := findEOCD(tail)
	if eocdIndex < 0 {
		return errors.New("fin d'archive introuvable")
	}
	eocd := tail[eocdIndex:]
	cdSize := int64(binary.LittleEndian.Uint32(eocd[12:]))
	cdOffset := int64(binary.LittleEndian.Uint32(eocd[16:]))
	if cdOffset == 0xffffffff || cdOffset+cdSize > stat.Size() {
		return errors.New("archive trop grande ou corrompue")
	}
	cd := make([]byte, cdSize)
	if _, err := f.ReadAt(cd, cdOffset); err != nil {
		return err
	}

	var digests []byte
	if err := chunkDigests(io.NewSectionReader(f, 0, cdOffset), cdOffset, &digests); err != nil {
		return err
	}
	if err := chunkDigests(bytes.NewReader(cd), cdSize, &digests); err != nil {
		return err
	}
	if err := chunkDigests(bytes.NewReader(eocd), int64(len(eocd)), &digests); err != nil {
		return err
	}
	top := sha256.New()
	top.Write([]byte{0x5a})
	top.Write(u32(uint32(len(digests) / sha256.Size)))
	top.Write(digests)

	signedData := bytes.Join([][]byte{
		prefixed(prefixed(u32(sigRSAPKCS1SHA256), prefixed(top.Sum(nil)))),
		prefixed(prefixed(s.cert)),
		prefixed(),
	}, nil)
	hashed := sha256.Sum256(signedData)
	signature, err := rsa.SignPKCS1v15(rand.Reader, s.key, crypto.SHA256, hashed[:])
	if err != nil {
		return err
	}
	publicKey, err := x509.MarshalPKIXPublicKey(&s.key.PublicKey)
	if err != nil {
		return err
	}
	signerBlock := bytes.Join([][]byte{
		prefixed(signedData),
		prefixed(prefixed(u32(sigRSAPKCS1SHA256), prefixed(signature))),
		prefixed(publicKey),
	}, nil)
	value := prefixed(prefixed(signerBlock))

	pair := bytes.Join([][]byte{u64(uint64(4 + len(value))), u32(v2BlockID), value}, nil)
	blockSize := uint64(len(pair) + 8 + len(sigBlockMagic))
	block := bytes.Join([][]byte{u64(blockSize), pair, u64(blockSize), []byte(sigBlockMagic)}, nil)

	newEOCD := append([]byte(nil), eocd...)
	binary.LittleEndian.PutUint32(newEOCD[16:], uint32(cdOffset+int64(len(block))))
	if err := f.Truncate(cdOffset); err != nil {
		return err
	}
	if _, err := f.WriteAt(bytes.Join([][]byte{block, cd, newEOCD}, nil), cdOffset); err != nil {
		return err
	}
	return f.Close()
}
