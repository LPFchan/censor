declare module '*.wasm' {
  const mod: WebAssembly.Module;
  export default mod;
}

interface Uint8Array {
  toBase64?: () => string;
}

interface Uint8ArrayConstructor {
  fromBase64?: (b64: string) => Uint8Array<ArrayBuffer>;
}
