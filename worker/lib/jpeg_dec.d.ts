declare function jpeg_dec(opts: object): Promise<{
  decode(bytes: Uint8Array, scaleDenom: number): { width: number; height: number; data: Uint8ClampedArray } | null;
}>;
export default jpeg_dec;
